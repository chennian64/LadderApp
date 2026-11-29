#ifndef EMBEDDEDSEARCHBRANCH_H
#define EMBEDDEDSEARCHBRANCH_H

// Embedded search branch（对齐 ZCode apps/zcode-cli/packages/core/src/embedded-search/
// capability.ts 与 runtime/methods/embedded-search-branch.ts）。
//
// 模型看到的内容搜索入口只有两种互斥形态：
//
//   embedded —— Bash 对当前 agent 可用：不下发 grep 工具，prompt 指导用 shell 的
//               `grep` 函数（随包 ugrep，GNU grep 语义 + 读 .gitignore）。
//   direct   —— Bash 不可用：保留 grep 工具（进程内 ripgrep），prompt 只提工具。
//
// 与 ZCode 的有意差异：我们在 embedded 分支仍保留 Glob 工具。ZCode 是 Glob/Grep 成对
// 移除，但 Git Bash 里的 GNU find 不读 .gitignore，移除 Glob 后枚举质量会退化。
//
// 判据只在这里算一次，工具面（AgentRegistry）与提示词面（PromptComposer）都必须调它 ——
// 否则会出现"工具已经没了、提示词还在教用工具"（或反之）的矛盾。
namespace EmbeddedSearchBranch {

// 分支总开关。默认开（同 ZCode 的 ENABLE_EMBEDDED_SEARCH_BRANCH 常量）。
// 环境变量 MV_EMBEDDED_SEARCH_BRANCH=0/false/off 可整体切回 direct 分支，
// 仅用于对照排查，不作为用户设置项。
bool enabled();

// 唯一判据：分支开关开启 && Bash 对当前 agent 可用 && shell 侧接管可投递。
// 第三项是本实现补的物理前提：ugrep.exe 不在位时 shell 里没有 grep 函数，
// 此时隐藏工具会让内容搜索在两个入口同时落空（ZCode 的 CMD / legacy shell
// fallback 正好是这种坏状态，见 docs/plan/trajectory/embedded-search-provider-visible.md）。
bool usesShell(bool bashAvailable);

} // namespace EmbeddedSearchBranch

#endif // EMBEDDEDSEARCHBRANCH_H
