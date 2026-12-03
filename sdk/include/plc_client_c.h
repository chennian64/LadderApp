#ifndef LADDERAPP_SDK_PLC_CLIENT_C_H
#define LADDERAPP_SDK_PLC_CLIENT_C_H

#include "plc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct plc_cli_s* plc_cli_t;

PLC_CLIENT_API plc_cli_t PLC_CALL plc_cli_create(void);
PLC_CLIENT_API void PLC_CALL plc_cli_destroy(plc_cli_t cli);
PLC_CLIENT_API const char* PLC_CALL plc_cli_last_error(plc_cli_t cli);
PLC_CLIENT_API void PLC_CALL plc_cli_free_string(char* p);

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_connect(
    plc_cli_t cli, const char* host, uint16_t port, int32_t timeout_ms);
PLC_CLIENT_API void PLC_CALL plc_cli_disconnect(plc_cli_t cli);
PLC_CLIENT_API int32_t PLC_CALL plc_cli_is_connected(plc_cli_t cli);

PLC_CLIENT_API void PLC_CALL plc_cli_set_token(plc_cli_t cli, const char* token);

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_login(
    plc_cli_t cli, const char* user, const char* password,
    int32_t timeout_ms, char** out_resp_json);
PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_logout(
    plc_cli_t cli, int32_t timeout_ms);

/* Generic LA1 RPC call (service_code matches ladderapp::proto::Service). */
PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_request(
    plc_cli_t cli, uint16_t service_code, const char* req_json,
    int32_t timeout_ms, char** out_resp_json);

/* Convenience wrappers over LA1 services */
PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_hello(
    plc_cli_t cli, int32_t timeout_ms, char** out_resp_json);

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_get_state(
    plc_cli_t cli, int32_t timeout_ms, char** out_resp_json);

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_set_state(
    plc_cli_t cli, const char* state_text, int32_t timeout_ms, char** out_resp_json);

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_download(
    plc_cli_t cli, int32_t online_change, const char* project_json,
    int32_t timeout_ms, char** out_resp_json);

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_get_vars(
    plc_cli_t cli, const char* names_json_or_null,
    int32_t timeout_ms, char** out_resp_json);

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_set_vars(
    plc_cli_t cli, const char* vars_json,
    int32_t timeout_ms, char** out_resp_json);

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_force_vars(
    plc_cli_t cli, const char* vars_json,
    int32_t timeout_ms, char** out_resp_json);

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_release_force(
    plc_cli_t cli, const char* names_json_or_null, int32_t release_all,
    int32_t timeout_ms, char** out_resp_json);

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_get_alarms(
    plc_cli_t cli, size_t max_events, const char* lang,
    int32_t timeout_ms, char** out_resp_json);

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_ack_alarms(
    plc_cli_t cli, const char* req_json,
    int32_t timeout_ms, char** out_resp_json);

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_get_diags(
    plc_cli_t cli, size_t max_entries, int32_t timeout_ms, char** out_resp_json);

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_get_logs(
    plc_cli_t cli, size_t max_entries, int32_t timeout_ms, char** out_resp_json);

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_get_task_stats(
    plc_cli_t cli, int32_t timeout_ms, char** out_resp_json);

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_get_trace(
    plc_cli_t cli, const char* name, size_t max_points,
    int32_t timeout_ms, char** out_resp_json);

#ifdef __cplusplus
}
#endif

#endif /* LADDERAPP_SDK_PLC_CLIENT_C_H */
