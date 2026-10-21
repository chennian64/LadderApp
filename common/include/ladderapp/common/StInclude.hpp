#pragma once
// common 模块：ST 源文本的 `{#include "file"}` 展开（IEC 61131-3 之外的扩展，
// matiec 用词法层的文件包含实现了它）。
//
// 参考实现：stage1_2/iec_flex.ll:540-548（指令词法 `"{#include"{空白}"…"{空白}"}"`）、
// :1025-1091（包含栈与 EOF 处理）、:583（MAX_INCLUDE_DEPTH = 16）。
// 与参考一致的是**文本级就地包含**：被包含文件的内容在指令处原样拼接，可嵌套；
// 不是模块/库导入（没有自己的作用域、没有一次只包含一份的保证）。
//
// 与参考的三处有意差异（都写在这里，别让人以为是漏了）：
//   1. 参考只在词法 INITIAL 状态认这条指令（POU 体内不认它，会掉进通用 pragma），
//      我们对源文本全文扫描 —— 但**注释（(* *) 与 // 两种）与字符串字面量里的
//      {#include} 一律不算**，这一条与参考等价（参考靠词法状态天然免疫）。
//      任意位置的包含是我们放宽的超集，方便把声明片段、TYPE 块放进单独文件。
//   2. 参考的搜索路径是 -I 目录 + "." + /lib + /usr/lib + /usr/lib/iec；我们按
//      "包含者所在目录 → 宿主给的工程目录 → 当前工作目录"找（PLC 工程自包含，
//      没有系统级安装目录的概念）。
//   3. 循环包含参考不查（只靠 16 层深度上限兜底），我们按规范路径查环并精确报错
//      —— 深度上限报"嵌套过深"会让人去数括号，而真实原因往往就是自己包含自己。

#include <string>
#include <utility>
#include <vector>

namespace ladderapp {

struct StIncludeDiag {
    std::string where;    // "文件:行:列" —— 真正出错的那一层（被包含文件里的位置）
    std::string message;  // 原因 + 包含链（"包含自 a.st:3 ← b.st:9"）
};

// 展开一个源文本里的全部 {#include}。展开结果带行号映射：诊断行号（展开文本里
// 的行）能映射回它真正来自哪个文件的哪一行 —— 被包含文件里的语法错必须报到那个
// 文件的行上，报到主文本的行号等于让用户去数拼接后的偏移。
class StIncludeMap {
public:
    // displayName：主源文本在诊断里的名字（通常传 POU 名）。
    explicit StIncludeMap(std::string displayName) : display_(std::move(displayName)) {}

    // selfDir：主源文本所在目录（可空）；baseDir：工程目录（可空）。
    // 成功返回 true。失败返回 false 且 diags() 非空、text() 退回原文 ——
    // 调用方应报错停止，不要把没展开的文本送进编译器（那会让 {#include}
    // 静默变成一条被忽略的 pragma，用户以为引入了、其实什么都没发生）。
    bool Expand(const std::string& source, const std::string& selfDir,
                const std::string& baseDir);

    const std::string& text() const { return text_; }
    const std::vector<StIncludeDiag>& diags() const { return diags_; }
    const std::vector<std::string>& files() const { return files_; }  // 按包含顺序，含重复
    bool hasIncludes() const { return !files_.empty(); }

    // 展开文本第 line 行第 col 列的位置文本："Main:12:5"（主文本的行）或
    // "lib.st:12:5"（被包含文件的行）。
    std::string Locate(int line, int col) const;

    // 该行是否来自主文本（不是被包含文件）。编辑器的消息面板按"POU + 行号"跳转，
    // 只有主文本的行号才有意义：被包含文件里的行必须把路径写进消息里。
    bool IsMainLine(int line) const;

private:
    std::string text_;
    std::string display_;
    std::vector<StIncludeDiag> diags_;
    std::vector<std::string> files_;
    // 展开文本每行 -> (来源文件显示名, 该文件里的行号)。行号 0 = 该行由拼接产生
    // （包含边界行），Locate 退回主文本。
    std::vector<std::pair<std::string, int>> lineSrc_;
};

}  // namespace ladderapp
