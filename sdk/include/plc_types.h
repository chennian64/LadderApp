#ifndef LADDERAPP_SDK_PLC_TYPES_H
#define LADDERAPP_SDK_PLC_TYPES_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32)
#  define PLC_CALL __cdecl
#  if defined(PLC_STATIC_DEFINE)
#    define PLC_RUNTIME_API
#    define PLC_CLIENT_API
#    define PLC_UI_API
#  else
#    if defined(PLC_RUNTIME_C_EXPORTS)
#      define PLC_RUNTIME_API __declspec(dllexport)
#    else
#      define PLC_RUNTIME_API __declspec(dllimport)
#    endif
#    if defined(PLC_CLIENT_C_EXPORTS)
#      define PLC_CLIENT_API __declspec(dllexport)
#    else
#      define PLC_CLIENT_API __declspec(dllimport)
#    endif
#    if defined(PLC_UI_C_EXPORTS)
#      define PLC_UI_API __declspec(dllexport)
#    else
#      define PLC_UI_API __declspec(dllimport)
#    endif
#  endif
#else
#  define PLC_CALL
#  define PLC_RUNTIME_API __attribute__((visibility("default")))
#  define PLC_CLIENT_API  __attribute__((visibility("default")))
#  define PLC_UI_API      __attribute__((visibility("default")))
#endif

typedef enum plc_status_t {
    PLC_OK                = 0,
    PLC_ERR_INVALID_ARG   = -1,
    PLC_ERR_NOT_LOADED    = -2,
    PLC_ERR_PARSE         = -3,
    PLC_ERR_COMPILE       = -4,
    PLC_ERR_STATE         = -5,
    PLC_ERR_NOT_FOUND     = -6,
    PLC_ERR_TYPE_MISMATCH = -7,
    PLC_ERR_ETHERCAT      = -8,
    PLC_ERR_NET           = -9,
    PLC_ERR_BUSY          = -10,
    PLC_ERR_UNSUPPORTED   = -11,
    PLC_ERR_IO            = -12,
    PLC_ERR_TIMEOUT       = -13,
    PLC_ERR_FORBIDDEN     = -14,
    PLC_ERR_INTERNAL      = -100
} plc_status_t;

typedef enum plc_run_state_t {
    PLC_STATE_STOPPED = 0,
    PLC_STATE_RUNNING = 1,
    PLC_STATE_PAUSED  = 2
} plc_run_state_t;

typedef enum plc_val_kind_t {
    PLC_VAL_INT  = 0,
    PLC_VAL_REAL = 1,
    PLC_VAL_STR  = 2
} plc_val_kind_t;

typedef struct plc_value_t {
    int32_t     kind;      /* plc_val_kind_t */
    int32_t     reserved;  /* 8-byte alignment padding */
    int64_t     i64;
    double      f64;
    const char* str;       /* UTF-8 string (valid per call contract) */
} plc_value_t;

typedef enum plc_task_action_t {
    PLC_TASK_START = 0,
    PLC_TASK_STOP  = 1,
    PLC_TASK_RESET = 2
} plc_task_action_t;

#ifdef __cplusplus
}
#endif

#endif /* LADDERAPP_SDK_PLC_TYPES_H */
