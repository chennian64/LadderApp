#ifndef LADDERAPP_SDK_PLC_UI_C_H
#define LADDERAPP_SDK_PLC_UI_C_H

#include "plc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct plc_ui_s* plc_ui_t;

typedef enum plc_ui_host_mode_t {
    PLC_UI_HOST_STANDALONE = 0, /* Independent top-level window */
    PLC_UI_HOST_OWNED      = 1, /* Popup window owned by parent_or_owner_hwnd */
    PLC_UI_HOST_EMBEDDED   = 2  /* Child HWND embedded inside parent_or_owner_hwnd */
} plc_ui_host_mode_t;

typedef enum plc_ui_view_mode_t {
    PLC_UI_VIEW_FULL_IDE       = 0, /* Full PLC IDE (menus, explorer, toolbox, tabs, docks) */
    PLC_UI_VIEW_POU_EDITOR     = 1, /* Single POU editor (LD/ST/FBD/SFC/CFC/IL) */
    PLC_UI_VIEW_DEVICE_MANAGER = 2, /* Device Manager (status, forces, trace, alarms, diags, logs) */
    PLC_UI_VIEW_VAR_MONITOR    = 3, /* POU variable declaration / live monitor table only */
    PLC_UI_VIEW_TRACE_VIEW     = 4, /* Device Manager Trace oscilloscope page */
    PLC_UI_VIEW_LADDER_CANVAS  = 5  /* Pure Ladder Diagram canvas (declaration pane hidden) */
} plc_ui_view_mode_t;

typedef enum plc_ui_flags_t {
    PLC_UI_FLAG_NONE              = 0u,
    PLC_UI_FLAG_HIDE_MENUBAR      = 1u << 0,
    PLC_UI_FLAG_HIDE_TOOLBARS     = 1u << 1,
    PLC_UI_FLAG_HIDE_STATUSBAR    = 1u << 2,
    PLC_UI_FLAG_HIDE_EXPLORER     = 1u << 3,
    PLC_UI_FLAG_HIDE_TOOLBOX      = 1u << 4,
    PLC_UI_FLAG_HIDE_BOTTOM_DOCKS = 1u << 5,
    PLC_UI_FLAG_HIDE_RUN_CONTROL  = 1u << 6,
    PLC_UI_FLAG_HIDE_AI_DOCK      = 1u << 7,
    PLC_UI_FLAG_READ_ONLY         = 1u << 8
} plc_ui_flags_t;

typedef struct plc_ui_options_t {
    uint32_t    struct_size;
    int32_t     host_mode;            /* plc_ui_host_mode_t */
    uintptr_t   parent_or_owner_hwnd; /* Win32 HWND (0 for none) */
    int32_t     view_mode;            /* plc_ui_view_mode_t */
    uint32_t    ui_flags;             /* bitmask of plc_ui_flags_t */
    const char* target_pou;           /* Optional POU name for POU_EDITOR/VAR_MONITOR/LADDER_CANVAS */
    const char* theme;                /* "dark" | "light" (NULL = "dark") */
    const char* language;             /* "zh_CN" | "en_US" (NULL = default) */
    const char* host_exe_path;        /* Optional path to ladderEditorHost.exe (NULL = auto-locate) */
    int32_t     x;
    int32_t     y;
    int32_t     width;                /* <=0 uses default (e.g. 1280) */
    int32_t     height;               /* <=0 uses default (e.g. 800) */
} plc_ui_options_t;

typedef void (PLC_CALL *plc_ui_event_cb)(
    void* user_data, const char* event_name, const char* payload_json);

PLC_UI_API void PLC_CALL plc_ui_options_init(plc_ui_options_t* opts);
PLC_UI_API plc_ui_t PLC_CALL plc_ui_create(const plc_ui_options_t* opts);
PLC_UI_API void PLC_CALL plc_ui_destroy(plc_ui_t ui);
PLC_UI_API const char* PLC_CALL plc_ui_last_error(plc_ui_t ui);
PLC_UI_API const char* PLC_CALL plc_ui_last_create_error(void);
PLC_UI_API void PLC_CALL plc_ui_free_string(char* p);

/* Window & appearance control */
PLC_UI_API uintptr_t PLC_CALL plc_ui_get_hwnd(plc_ui_t ui);
PLC_UI_API plc_status_t PLC_CALL plc_ui_show(plc_ui_t ui, int32_t visible);
PLC_UI_API plc_status_t PLC_CALL plc_ui_set_bounds(
    plc_ui_t ui, int32_t x, int32_t y, int32_t width, int32_t height);
PLC_UI_API plc_status_t PLC_CALL plc_ui_set_view_mode(
    plc_ui_t ui, int32_t view_mode, const char* target_pou);
PLC_UI_API plc_status_t PLC_CALL plc_ui_set_flags(plc_ui_t ui, uint32_t ui_flags);
PLC_UI_API plc_status_t PLC_CALL plc_ui_set_theme(plc_ui_t ui, const char* theme);

/* Project & POU operations */
PLC_UI_API plc_status_t PLC_CALL plc_ui_open_project_file(
    plc_ui_t ui, const char* ldproj_path);
PLC_UI_API plc_status_t PLC_CALL plc_ui_open_project_json(
    plc_ui_t ui, const char* project_json);
PLC_UI_API plc_status_t PLC_CALL plc_ui_save_project_file(
    plc_ui_t ui, const char* ldproj_path);
PLC_UI_API plc_status_t PLC_CALL plc_ui_get_project_json(
    plc_ui_t ui, char** out_project_json);
PLC_UI_API plc_status_t PLC_CALL plc_ui_open_pou(
    plc_ui_t ui, const char* pou_name);
PLC_UI_API plc_status_t PLC_CALL plc_ui_compile_check(
    plc_ui_t ui, char** out_diags_json);

/* Device connection & download */
PLC_UI_API plc_status_t PLC_CALL plc_ui_connect_device(
    plc_ui_t ui, const char* host, uint16_t la1_port);
PLC_UI_API plc_status_t PLC_CALL plc_ui_disconnect_device(plc_ui_t ui);
PLC_UI_API plc_status_t PLC_CALL plc_ui_download_to_device(
    plc_ui_t ui, int32_t online_change);

/* Event subscription */
PLC_UI_API plc_status_t PLC_CALL plc_ui_set_event_callback(
    plc_ui_t ui, plc_ui_event_cb cb, void* user_data);

#ifdef __cplusplus
}
#endif

#endif /* LADDERAPP_SDK_PLC_UI_C_H */
