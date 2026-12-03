#ifndef LADDERAPP_SDK_PLC_RUNTIME_C_H
#define LADDERAPP_SDK_PLC_RUNTIME_C_H

#include "plc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct plc_rt_s* plc_rt_t;

typedef struct plc_rt_options_t {
    uint32_t    struct_size;
    int32_t     cycle_us;            /* <= 0: use project configuration */
    int32_t     fake_mode;           /* 0: hardware mode, 1: fake simulation mode */
    const char* io_mode;             /* NULL/"" = follow project; "virtual"|"ethercat"|"off" */
    const char* boot_dir;            /* NULL/"" = default "boot" */
    const char* native_include_dir;  /* NULL/"" = auto-detect */
    int32_t     device_server_port;  /* -1 = follow project, 0 = disabled, >0 = port */
    int32_t     modbus_port;         /* -1 = follow project, 0 = disabled, >0 = port */
    int32_t     opcua_port;          /* -1 = follow project, 0 = disabled, >0 = port */
    uint32_t    log_capacity;        /* 0 = default (500) */
} plc_rt_options_t;

/* ---- Lifecycle & Diagnostics ---- */
PLC_RUNTIME_API void PLC_CALL plc_rt_options_init(plc_rt_options_t* opts);
PLC_RUNTIME_API plc_rt_t PLC_CALL plc_rt_create(const plc_rt_options_t* opts);
PLC_RUNTIME_API void PLC_CALL plc_rt_destroy(plc_rt_t rt);
PLC_RUNTIME_API const char* PLC_CALL plc_rt_last_error(plc_rt_t rt);
PLC_RUNTIME_API const char* PLC_CALL plc_rt_version(void);
PLC_RUNTIME_API void PLC_CALL plc_rt_free_string(char* p);

/* ---- Project Loading, Compiling & Online Change ---- */
PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_load_file(
    plc_rt_t rt, const char* project_path, const char* include_dir);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_load_json(
    plc_rt_t rt, const char* project_json, const char* include_dir);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_load_boot(plc_rt_t rt);
PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_save_boot(plc_rt_t rt);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_online_change(
    plc_rt_t rt, const char* project_json, char** out_report_json);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_dump_program(
    plc_rt_t rt, char** out_prog_json);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_compile_check(
    const char* project_json, const char* include_dir, char** out_diags_json);

/* ---- Bus, Execution & Tasks ---- */
PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_list_adapters(
    plc_rt_t rt, char** out_adapters_json);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_start_ethercat(
    plc_rt_t rt, const char* adapter_name);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_start_scan(plc_rt_t rt);
PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_stop_scan(plc_rt_t rt);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_set_state(
    plc_rt_t rt, plc_run_state_t state);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_state(
    plc_rt_t rt, plc_run_state_t* out_state);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_status_json(
    plc_rt_t rt, char** out_status_json);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_reset(
    plc_rt_t rt, int32_t cold);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_reset_origin(plc_rt_t rt);
PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_single_cycle(plc_rt_t rt);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_task_control(
    plc_rt_t rt, const char* task_name, plc_task_action_t action);

/* ---- Online Debugging ---- */
PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_debug_set_breakpoints_json(
    plc_rt_t rt, const char* bps_json);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_debug_step(plc_rt_t rt);
PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_debug_continue(plc_rt_t rt);
PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_debug_disable(plc_rt_t rt);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_debug_status_json(
    plc_rt_t rt, char** out_debug_json);

/* ---- Variables & Forces (Hot Path POD + Batch + JSON) ---- */
PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_read_i64(
    plc_rt_t rt, const char* name, int64_t* out_val);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_read_f64(
    plc_rt_t rt, const char* name, double* out_val);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_read_str(
    plc_rt_t rt, const char* name, char* out_buf, size_t buf_size, size_t* out_len);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_write_i64(
    plc_rt_t rt, const char* name, int64_t val);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_write_f64(
    plc_rt_t rt, const char* name, double val);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_write_str(
    plc_rt_t rt, const char* name, const char* val);

/* Reads multiple variables under a single lock.
 * For PLC_VAL_STR entries, strings are packed into str_arena (NUL-terminated) when
 * str_arena != NULL and space permits; otherwise out_vals[i].str is NULL.
 */
PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_read_batch(
    plc_rt_t rt,
    const char* const* names,
    size_t count,
    plc_value_t* out_vals,
    uint8_t* out_found,
    char* str_arena,
    size_t str_arena_bytes);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_read_vars_json(
    plc_rt_t rt, const char* names_json_or_null, char** out_vars_json);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_write_vars_json(
    plc_rt_t rt, const char* vars_json, char** out_result_json);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_write_text_vars_json(
    plc_rt_t rt, const char* vars_text_json, char** out_result_json);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_force_i64(
    plc_rt_t rt, const char* name, int64_t val);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_force_f64(
    plc_rt_t rt, const char* name, double val);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_force_str(
    plc_rt_t rt, const char* name, const char* val);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_release_force(
    plc_rt_t rt, const char* name);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_release_all_forces(
    plc_rt_t rt, size_t* out_released);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_forces_json(
    plc_rt_t rt, char** out_forces_json);

/* ---- Virtual I/O Injection & Readback ---- */
PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_io_set_input_bit(
    plc_rt_t rt, int32_t slave, int32_t bit_idx, int32_t value);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_io_get_output_bit(
    plc_rt_t rt, int32_t slave, int32_t bit_idx, int32_t* out_value);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_io_write_input_bytes(
    plc_rt_t rt, int32_t slave, int32_t start_bit, const uint8_t* data, size_t byte_count);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_io_read_output_bytes(
    plc_rt_t rt, int32_t slave, int32_t start_bit, uint8_t* out_data, size_t byte_count);

/* ---- Embedded Interop Servers (LA1 / Modbus TCP / OPC UA) ---- */
PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_start_device_server(
    plc_rt_t rt, uint16_t port, uint16_t* out_actual_port);
PLC_RUNTIME_API void PLC_CALL plc_rt_stop_device_server(plc_rt_t rt);
PLC_RUNTIME_API uint16_t PLC_CALL plc_rt_device_server_port(plc_rt_t rt);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_start_modbus(
    plc_rt_t rt, uint16_t port, uint16_t* out_actual_port);
PLC_RUNTIME_API void PLC_CALL plc_rt_stop_modbus(plc_rt_t rt);
PLC_RUNTIME_API uint16_t PLC_CALL plc_rt_modbus_port(plc_rt_t rt);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_start_opcua(
    plc_rt_t rt, uint16_t port, uint16_t* out_actual_port);
PLC_RUNTIME_API void PLC_CALL plc_rt_stop_opcua(plc_rt_t rt);
PLC_RUNTIME_API uint16_t PLC_CALL plc_rt_opcua_port(plc_rt_t rt);

/* ---- Structured Introspection, Trace, Alarms & Logs (JSON) ---- */
PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_symbols_json(
    plc_rt_t rt, char** out_symbols_json);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_task_stats_json(
    plc_rt_t rt, char** out_stats_json);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_memory_json(
    plc_rt_t rt, char** out_memory_json);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_alarms_json(
    plc_rt_t rt, size_t max_events, const char* lang, char** out_alarms_json);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_ack_alarms_json(
    plc_rt_t rt, const char* req_json, char** out_resp_json);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_raise_alarm_event(
    plc_rt_t rt, const char* alarm_name);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_configure_trace_json(
    plc_rt_t rt, const char* name, const char* config_json);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_trace_control(
    plc_rt_t rt, const char* name, const char* action);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_trace_json(
    plc_rt_t rt, const char* name, size_t max_points, char** out_trace_json);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_trace_csv(
    plc_rt_t rt, const char* name, char** out_csv);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_logs_json(
    plc_rt_t rt, size_t max_entries, uint32_t level_mask, int32_t category,
    const char* source, uint64_t before_seq, char** out_logs_json);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_diags_json(
    plc_rt_t rt, size_t max_entries, uint32_t severity_mask, int32_t category,
    int32_t unacked_only, char** out_diags_json);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_ack_diags(
    plc_rt_t rt, size_t* out_acked);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_clear_diags(
    plc_rt_t rt, size_t* out_cleared);

/* ---- Async Event Callbacks (dispatched on dedicated SDK callback thread) ---- */
typedef void (PLC_CALL *plc_log_cb)(void* user_data, const char* entry_json);
typedef void (PLC_CALL *plc_diag_cb)(void* user_data, const char* entry_json);
typedef void (PLC_CALL *plc_state_cb)(void* user_data, int32_t old_state, int32_t new_state);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_set_log_callback(
    plc_rt_t rt, plc_log_cb cb, void* user_data);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_set_diag_callback(
    plc_rt_t rt, plc_diag_cb cb, void* user_data);

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_set_state_callback(
    plc_rt_t rt, plc_state_cb cb, void* user_data);

#ifdef __cplusplus
}
#endif

#endif /* LADDERAPP_SDK_PLC_RUNTIME_C_H */
