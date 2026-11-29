// RgBridge.h —— 内嵌 ripgrep 引擎的 C ABI。
//
// 引擎实现在 rg_bridge/（Rust，crate-type=staticlib），产物 rg_bridge.lib 直接链进
// MarkdownRender.dll。**不放任何 C++ 类型在这一层**：Rust 只认 C ABI，跨边界一律
// UTF-8 + 裸指针，字符串所有权留在 Rust，仅在回调期间有效。
//
// 与 rg.exe 的关系：
//   - .lib 存在（编译期定义 MV_EMBEDDED_RG）→ 走进程内引擎，省掉每次 ~65ms 的
//     进程创建，并且能协作取消；
//   - .lib 缺失或引擎返回 2（内部错误）→ 自动回退到原来的 QProcess + rg.exe 路径，
//     行为与今天完全一致，零回归风险。
//
// 返回值约定：
//   0 = 正常结束
//   1 = pattern/glob 无效（确定性失败，调用方应把 err_out 回给模型，不要再回退）
//   2 = 参数或内部错误（调用方应回退到 rg.exe）
//   3 = 被 stop 回调取消
#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct RgMatchEvent
{
    const char* path;         // 绝对路径，'\\' 已归一为 '/'
    const char* line_text;    // UTF-8，已去掉行尾换行；可能被调用方截断
    long long   line_number;  // 1-based
    int         kind;         // 0 = 命中行，1 = 上下文行
} RgMatchEvent;

typedef void (*RgEmitFn)(void* user, const RgMatchEvent* ev);
typedef int  (*RgStopFn)(void* user);   // 返回非 0 表示取消

typedef struct RgSearchOptions
{
    const char*        root;            // 搜索根（目录或单文件，绝对路径）
    const char*        pattern;         // 正则（fixed_strings=1 时按字面量）
    const char* const* include_globs;   // 例如 "**/*.cs"；为空表示不限
    size_t             include_count;
    const char* const* exclude_globs;   // 例如 "**/node_modules/**"；不带 '!'
    size_t             exclude_count;
    int                ignore_case;
    int                fixed_strings;
    int                context_before;
    int                context_after;
    int                max_results;     // 全局命中上限，<= 0 表示不限
    int                max_depth;       // <= 0 表示不限
    int                multiline;       // 1 = rg -U：pattern 可跨行（同时开在 matcher 与 searcher 上）
    int                max_files;       // files/count 模式：最多保留多少个不同文件的命中，<= 0 不限
    const char*        file_type;       // ripgrep 内置类型名（cpp/ts/py），空串表示不过滤
} RgSearchOptions;

int         rg_engine_available(void);   // 静态库已链入则返回 1
const char* rg_engine_version(void);
int         rg_search(const RgSearchOptions* opt, void* user, RgEmitFn emit, RgStopFn stop, char** err_out);
void        rg_free_string(char* s);

#ifdef __cplusplus
}
#endif
