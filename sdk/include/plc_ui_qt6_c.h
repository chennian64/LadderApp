#ifndef LADDERAPP_SDK_PLC_UI_QT6_C_H
#define LADDERAPP_SDK_PLC_UI_QT6_C_H

#include "plc_ui_c.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Optional in-process C ABI for hosts built with the exact same Qt6 version & MSVC CRT.
 * Allows embedding EditorWindow (full IDE or single sub-control view) directly as a QWidget*
 * inside the host's QApplication without IPC.
 */
typedef struct plc_qt6_ui_s* plc_qt6_ui_t;

PLC_UI_API plc_qt6_ui_t PLC_CALL plc_qt6_ui_create(
    void* parent_qwidget,
    int32_t host_mode,
    int32_t view_mode,
    uint32_t ui_flags,
    const char* target_pou,
    const char* theme);

PLC_UI_API void PLC_CALL plc_qt6_ui_destroy(plc_qt6_ui_t ui);
PLC_UI_API void* PLC_CALL plc_qt6_ui_widget(plc_qt6_ui_t ui);
PLC_UI_API void PLC_CALL plc_qt6_ui_free_string(char* p);

PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_set_view_mode(
    plc_qt6_ui_t ui, int32_t view_mode, const char* target_pou);
PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_set_theme(
    plc_qt6_ui_t ui, const char* theme);

PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_open_project_file(
    plc_qt6_ui_t ui, const char* ldproj_path);
PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_open_project_json(
    plc_qt6_ui_t ui, const char* project_json);
PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_get_project_json(
    plc_qt6_ui_t ui, char** out_project_json);
PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_open_pou(
    plc_qt6_ui_t ui, const char* pou_name);
PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_compile_check(
    plc_qt6_ui_t ui, char** out_diags_json);

PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_connect_device(
    plc_qt6_ui_t ui, const char* host, uint16_t la1_port);
PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_disconnect_device(plc_qt6_ui_t ui);
PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_download_to_device(
    plc_qt6_ui_t ui, int32_t online_change);

PLC_UI_API plc_status_t PLC_CALL plc_qt6_ui_set_event_callback(
    plc_qt6_ui_t ui, plc_ui_event_cb cb, void* user_data);

#ifdef __cplusplus
}
#endif

#endif /* LADDERAPP_SDK_PLC_UI_QT6_C_H */
