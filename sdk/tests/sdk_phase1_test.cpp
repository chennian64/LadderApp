#include "plc_runtime_c.h"
#include "plc_client_c.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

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

const char* kSampleProjV1 = R"json({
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
      "text": "PROGRAM Main\nVAR\n  cnt : DINT := 0;\n  gain : REAL := 1.5;\n  msg : STRING[32] := 'hello';\n  in_bit AT %IX0.0 : BOOL;\n  out_bit AT %QX0.0 : BOOL;\nEND_VAR\ncnt := cnt + 1;\nout_bit := in_bit;\nEND_PROGRAM\n"
    }
  ]
})json";

const char* kSampleProjV2 = R"json({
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
      "text": "PROGRAM Main\nVAR\n  cnt : DINT := 0;\n  gain : REAL := 2.25;\n  msg : STRING[32] := 'v2';\n  bonus : DINT := 0;\n  in_bit AT %IX0.0 : BOOL;\n  out_bit AT %QX0.0 : BOOL;\nEND_VAR\ncnt := cnt + 2;\nIF bonus = 0 THEN\n  bonus := 77;\nEND_IF;\nout_bit := in_bit;\nEND_PROGRAM\n"
    }
  ]
})json";

const char* kBadProj = R"json({
  "format": 6,
  "pous": [
    {
      "name": "Main",
      "kind": "program",
      "language": "st",
      "text": "PROGRAM Main\nVAR\n  x : DINT;\nEND_VAR\nunknown_sym := 1;\nEND_PROGRAM\n"
    }
  ]
})json";

struct CallbackCounters {
    std::atomic<int> logs{0};
    std::atomic<int> states{0};
    plc_rt_t rt{nullptr};
    std::atomic<int> reentrantReads{0};
};

void PLC_CALL OnLog(void* ud, const char* entry_json) {
    auto* c = static_cast<CallbackCounters*>(ud);
    if (entry_json && entry_json[0] != '\0') {
        c->logs.fetch_add(1, std::memory_order_relaxed);
    }
}

void PLC_CALL OnState(void* ud, int32_t old_state, int32_t new_state) {
    (void)old_state;
    (void)new_state;
    auto* c = static_cast<CallbackCounters*>(ud);
    c->states.fetch_add(1, std::memory_order_relaxed);
    if (c->rt) {
        int64_t val = 0;
        if (plc_rt_read_i64(c->rt, "cnt", &val) == PLC_OK) {
            c->reentrantReads.fetch_add(1, std::memory_order_relaxed);
        }
    }
}

void RunTests() {
    // 1. Static compile check (good and bad)
    char* diags = nullptr;
    CHECK(plc_rt_compile_check(kSampleProjV1, nullptr, &diags) == PLC_OK);
    CHECK(diags != nullptr && std::strstr(diags, "\"ok\":true") != nullptr);
    plc_rt_free_string(diags);
    diags = nullptr;

    CHECK(plc_rt_compile_check(kBadProj, nullptr, &diags) == PLC_ERR_COMPILE);
    CHECK(diags != nullptr && std::strstr(diags, "\"ok\":false") != nullptr);
    plc_rt_free_string(diags);
    diags = nullptr;

    // 2. Runtime create with fake mode + virtual IO
    plc_rt_options_t opts;
    plc_rt_options_init(&opts);
    opts.fake_mode = 1;
    opts.io_mode = "virtual";
    opts.cycle_us = 2000;

    plc_rt_t rt = plc_rt_create(&opts);
    REQUIRE(rt != nullptr);
    CHECK(plc_rt_version() != nullptr);

    CallbackCounters cb;
    cb.rt = rt;
    CHECK(plc_rt_set_log_callback(rt, &OnLog, &cb) == PLC_OK);
    CHECK(plc_rt_set_state_callback(rt, &OnState, &cb) == PLC_OK);

    REQUIRE(plc_rt_load_json(rt, kSampleProjV1, nullptr) == PLC_OK);

    // Single cycle test before starting scan thread
    CHECK(plc_rt_io_set_input_bit(rt, -1, 0, 1) == PLC_OK);
    CHECK(plc_rt_single_cycle(rt) == PLC_OK);

    int64_t cnt = 0;
    double gain = 0.0;
    char msg[64] = {};
    size_t msgLen = 0;
    CHECK(plc_rt_read_i64(rt, "cnt", &cnt) == PLC_OK);
    CHECK(cnt == 1);
    CHECK(plc_rt_read_f64(rt, "gain", &gain) == PLC_OK);
    CHECK(gain > 1.49 && gain < 1.51);
    CHECK(plc_rt_read_str(rt, "msg", msg, sizeof(msg), &msgLen) == PLC_OK);
    CHECK(std::strcmp(msg, "hello") == 0);

    int32_t outBit = 0;
    CHECK(plc_rt_io_get_output_bit(rt, -1, 0, &outBit) == PLC_OK);
    CHECK(outBit == 1);

    // Batch POD read with string arena
    const char* batchNames[] = {"cnt", "gain", "msg", "missing_var"};
    plc_value_t batchVals[4] = {};
    uint8_t batchFound[4] = {};
    char arena[256] = {};
    CHECK(plc_rt_read_batch(rt, batchNames, 4, batchVals, batchFound, arena, sizeof(arena)) == PLC_OK);
    CHECK(batchFound[0] == 1 && batchVals[0].kind == PLC_VAL_INT && batchVals[0].i64 == 1);
    CHECK(batchFound[1] == 1 && batchVals[1].kind == PLC_VAL_REAL && batchVals[1].f64 > 1.49);
    CHECK(batchFound[2] == 1 && batchVals[2].kind == PLC_VAL_STR &&
          batchVals[2].str != nullptr && std::strcmp(batchVals[2].str, "hello") == 0);
    CHECK(batchFound[3] == 0);

    // Start scan + online change + force + LA1 client
    REQUIRE(plc_rt_start_ethercat(rt, "") == PLC_OK);
    REQUIRE(plc_rt_start_scan(rt) == PLC_OK);
    std::this_thread::sleep_for(std::chrono::milliseconds(40));

    int64_t cntBeforeOc = 0;
    CHECK(plc_rt_read_i64(rt, "cnt", &cntBeforeOc) == PLC_OK);
    CHECK(cntBeforeOc > 1);

    char* ocRep = nullptr;
    CHECK(plc_rt_online_change(rt, kSampleProjV2, &ocRep) == PLC_OK);
    CHECK(ocRep != nullptr && std::strstr(ocRep, "\"ok\":true") != nullptr);
    plc_rt_free_string(ocRep);

    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    int64_t bonus = 0;
    CHECK(plc_rt_read_i64(rt, "bonus", &bonus) == PLC_OK);
    CHECK(bonus == 77);

    // Force cnt = 999 while scanning
    CHECK(plc_rt_force_i64(rt, "cnt", 999) == PLC_OK);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    int64_t forcedCnt = 0;
    CHECK(plc_rt_read_i64(rt, "cnt", &forcedCnt) == PLC_OK);
    CHECK(forcedCnt == 999);
    CHECK(plc_rt_release_force(rt, "cnt") == PLC_OK);

    // Start DeviceServer on ephemeral port and connect with plc_client_c
    uint16_t devPort = 0;
    REQUIRE(plc_rt_start_device_server(rt, 0, &devPort) == PLC_OK);
    REQUIRE(devPort > 0);

    plc_cli_t cli = plc_cli_create();
    REQUIRE(cli != nullptr);
    REQUIRE(plc_cli_connect(cli, "127.0.0.1", devPort, 3000) == PLC_OK);
    CHECK(plc_cli_is_connected(cli) == 1);

    char* resp = nullptr;
    CHECK(plc_cli_hello(cli, 3000, &resp) == PLC_OK);
    CHECK(resp != nullptr && std::strstr(resp, "\"ok\":true") != nullptr);
    plc_cli_free_string(resp);
    resp = nullptr;

    CHECK(plc_cli_get_vars(cli, "[\"bonus\",\"msg\"]", 3000, &resp) == PLC_OK);
    CHECK(resp != nullptr && std::strstr(resp, "77") != nullptr);
    plc_cli_free_string(resp);
    resp = nullptr;

    CHECK(plc_cli_set_vars(cli, "{\"bonus\":123}", 3000, &resp) == PLC_OK);
    plc_cli_free_string(resp);
    resp = nullptr;

    int64_t bonusAfterCli = 0;
    CHECK(plc_rt_read_i64(rt, "bonus", &bonusAfterCli) == PLC_OK);
    CHECK(bonusAfterCli == 123);

    CHECK(plc_cli_set_state(cli, "pause", 3000, &resp) == PLC_OK);
    plc_cli_free_string(resp);

    plc_run_state_t st = PLC_STATE_RUNNING;
    CHECK(plc_rt_get_state(rt, &st) == PLC_OK);
    CHECK(st == PLC_STATE_PAUSED);

    plc_cli_disconnect(cli);
    plc_cli_destroy(cli);

    // Wait briefly for async callback thread to drain
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    CHECK(cb.logs.load() > 0);
    CHECK(cb.states.load() >= 2);
    CHECK(cb.reentrantReads.load() >= 1);

    plc_rt_destroy(rt);
}

}  // namespace

int main() {
    RunTests();
    if (g_failures > 0) {
        std::fprintf(stderr, "sdk_phase1_test FAILED (%d failures)\n", g_failures);
        return 1;
    }
    std::printf("sdk_phase1_test PASSED\n");
    return 0;
}
