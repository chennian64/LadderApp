#include "plc_runtime_c.h"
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
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

namespace {

int g_failures = 0;

#define CHECK(cond)                                                               \
    do {                                                                          \
        if (!(cond)) {                                                            \
            ++g_failures;                                                         \
            std::fprintf(stderr, "CHECK failed: %s (line %d)\n", #cond, __LINE__);\
        }                                                                         \
    } while (0)

#define REQUIRE(cond)                                                               \
    do {                                                                            \
        if (!(cond)) {                                                              \
            ++g_failures;                                                           \
            std::fprintf(stderr, "REQUIRE failed: %s (line %d)\n", #cond, __LINE__);\
            return;                                                                 \
        }                                                                           \
    } while (0)

const char* kTestProjectJson = R"json({
  "format": 6,
  "ethercat": {
    "cycleUs": 2000,
    "axes": [],
    "ioBits": []
  },
  "io": {
    "mode": "virtual",
    "inputBytes": 4,
    "outputBytes": 4,
    "map": []
  },
  "pous": [
    {
      "name": "Main",
      "kind": "program",
      "language": "st",
      "text": "PROGRAM Main\nVAR\n  tick : DINT := 0;\nEND_VAR\ntick := tick + 1;\nEND_PROGRAM\n"
    }
  ]
})json";

struct UiEvents {
    std::atomic<int> loaded{0};
    std::atomic<int> connected{0};
};

void PLC_CALL OnUiEvent(void* ud, const char* event_name, const char* payload_json) {
    auto* ev = static_cast<UiEvents*>(ud);
    if (!event_name) return;
    if (std::strcmp(event_name, "project_loaded") == 0) {
        ev->loaded.fetch_add(1, std::memory_order_relaxed);
    } else if (std::strcmp(event_name, "device_connection_changed") == 0) {
        if (payload_json && std::strstr(payload_json, "true") != nullptr) {
            ev->connected.fetch_add(1, std::memory_order_relaxed);
        }
    }
}

void PumpWin32Messages(int ms) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (std::chrono::steady_clock::now() < end) {
        MSG msg;
        while (::PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            ::TranslateMessage(&msg);
            ::DispatchMessageW(&msg);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

void RunTests() {
    // Create a host Win32 parent window (zero Qt in this test binary!)
    WNDCLASSW wc{};
    wc.lpfnWndProc = ::DefWindowProcW;
    wc.hInstance = ::GetModuleHandleW(nullptr);
    wc.lpszClassName = L"LadderSdkHostTestWnd";
    ::RegisterClassW(&wc);

    HWND hostHwnd = ::CreateWindowExW(
        0, wc.lpszClassName, L"HostApp",
        WS_OVERLAPPEDWINDOW, 100, 100, 1024, 720,
        nullptr, nullptr, wc.hInstance, nullptr);
    REQUIRE(hostHwnd != nullptr);

    // Start in-process runtime with LA1 DeviceServer on ephemeral port
    plc_rt_options_t rtOpts;
    plc_rt_options_init(&rtOpts);
    rtOpts.fake_mode = 1;
    rtOpts.io_mode = "virtual";
    plc_rt_t rt = plc_rt_create(&rtOpts);
    REQUIRE(rt != nullptr);
    REQUIRE(plc_rt_load_json(rt, kTestProjectJson, nullptr) == PLC_OK);
    REQUIRE(plc_rt_start_ethercat(rt, "") == PLC_OK);
    REQUIRE(plc_rt_start_scan(rt) == PLC_OK);

    uint16_t devPort = 0;
    REQUIRE(plc_rt_start_device_server(rt, 0, &devPort) == PLC_OK);
    REQUIRE(devPort > 0);

    // 1. Embedded Full IDE inside Win32 hostHwnd
    plc_ui_options_t uiOpts;
    plc_ui_options_init(&uiOpts);
    uiOpts.host_mode = PLC_UI_HOST_EMBEDDED;
    uiOpts.parent_or_owner_hwnd = reinterpret_cast<uintptr_t>(hostHwnd);
    uiOpts.view_mode = PLC_UI_VIEW_FULL_IDE;
    uiOpts.width = 960;
    uiOpts.height = 640;

    plc_ui_t uiEmbedded = plc_ui_create(&uiOpts);
    REQUIRE(uiEmbedded != nullptr);
    const uintptr_t childHwnd = plc_ui_get_hwnd(uiEmbedded);
    CHECK(childHwnd != 0);
    CHECK(::GetParent(reinterpret_cast<HWND>(childHwnd)) == hostHwnd);

    UiEvents events;
    CHECK(plc_ui_set_event_callback(uiEmbedded, &OnUiEvent, &events) == PLC_OK);
    CHECK(plc_ui_set_bounds(uiEmbedded, 10, 10, 900, 600) == PLC_OK);
    CHECK(plc_ui_open_project_json(uiEmbedded, kTestProjectJson) == PLC_OK);

    char* diags = nullptr;
    CHECK(plc_ui_compile_check(uiEmbedded, &diags) == PLC_OK);
    CHECK(diags != nullptr && std::strstr(diags, "\"ok\":true") != nullptr);
    plc_ui_free_string(diags);

    // Test switching into sub-control modes
    CHECK(plc_ui_set_view_mode(uiEmbedded, PLC_UI_VIEW_POU_EDITOR, "Main") == PLC_OK);
    CHECK(plc_ui_set_view_mode(uiEmbedded, PLC_UI_VIEW_VAR_MONITOR, "Main") == PLC_OK);
    CHECK(plc_ui_set_view_mode(uiEmbedded, PLC_UI_VIEW_DEVICE_MANAGER, nullptr) == PLC_OK);

    // Connect embedded UI to in-process runtime over LA1
    CHECK(plc_ui_connect_device(uiEmbedded, "127.0.0.1", devPort) == PLC_OK);
    PumpWin32Messages(600);
    CHECK(events.loaded.load() >= 1);
    CHECK(events.connected.load() >= 1);

    // 2. Simultaneous Owned popup window (Device Trace sub-view)
    plc_ui_options_t ownedOpts;
    plc_ui_options_init(&ownedOpts);
    ownedOpts.host_mode = PLC_UI_HOST_OWNED;
    ownedOpts.parent_or_owner_hwnd = reinterpret_cast<uintptr_t>(hostHwnd);
    ownedOpts.view_mode = PLC_UI_VIEW_TRACE_VIEW;
    ownedOpts.width = 720;
    ownedOpts.height = 480;

    plc_ui_t uiOwned = plc_ui_create(&ownedOpts);
    REQUIRE(uiOwned != nullptr);
    CHECK(plc_ui_get_hwnd(uiOwned) != 0);
    CHECK(plc_ui_set_theme(uiOwned, "light") == PLC_OK);

    plc_ui_destroy(uiOwned);
    plc_ui_destroy(uiEmbedded);
    plc_rt_destroy(rt);
    ::DestroyWindow(hostHwnd);
}

}  // namespace

int main() {
    RunTests();
    if (g_failures > 0) {
        std::fprintf(stderr, "sdk_phase3_test FAILED (%d failures)\n", g_failures);
        return 1;
    }
    std::printf("sdk_phase3_test PASSED\n");
    return 0;
}
