#pragma once
// =============================================================================
// XmlLite —— 零依赖的极简 XML 读写（PLCopen/IEC 61131-10 导入导出用）
//
// 为什么自己写而不用 Qt：common/ 是全仓的地基库（runtime 不链 Qt），PLCopen
// 导入导出必须放在 common/ 才能让运行时与编辑器共同使用。而工程里唯一的 XML
// 能力（Qt6::Xml / QXmlStreamReader）只在 editor/ladder 的链接域里。
// PLCopen 交换格式只用到 XML 的很小子集（元素/属性/文本/CDATA/注释），不值得
// 为它引入第三方解析器 —— 这里就是那个子集的完整实现。
//
// 不支持（也是不需要的）：DTD、XML Schema 校验、命名空间解析（前缀原样保留在
// 标签名里，调用方按原名匹配 —— PLCopen 的默认命名空间不参与结构判断）、
// PI 指令（跳过）、实体展开（只展开五个预定义实体）。
// =============================================================================
#include <string>
#include <utility>
#include <vector>

namespace ladderapp {
namespace xml {

struct Node {
    std::string name;                                            // 标签名（含前缀原文）
    std::vector<std::pair<std::string, std::string>> attrs;      // 属性（有序）
    std::string text;                                            // 直接文本（多段拼接，已解转义）
    std::vector<Node> children;

    // 首个同名子元素（不含孙辈）；没有返回 nullptr
    const Node* Child(const std::string& name) const;
    // 全部同名子元素（按出现序）
    std::vector<const Node*> Children(const std::string& name) const;
    // 属性值；不存在给 dflt
    std::string Attr(const std::string& name,
                     const std::string& dflt = std::string()) const;
    bool HasAttr(const std::string& name) const;
};

// 解析整个文档到树。根是第一个元素（<?xml?>/注释/DOCTYPE 跳过；**没有**根元素
// 或根之后还有第二个顶层元素时算错误）。失败返回 false 并给 err（带行列）。
bool Parse(const std::string& text, Node& root, std::string& err);

// ---- 生成 ----
// 元素开闭配对用栈式 API（Open/Close）或一次性 Leaf；文本统一转义，CDATA 原文
// 用 Cdata()。缩进固定空格，便于 diff 与人工检查。
class Writer {
public:
    explicit Writer(int indent = 2) : indent_(indent > 0 ? indent : 2) {}

    void Header();   // <?xml version="1.0" encoding="utf-8"?>（一次）
    // <name ...>：同名的深度栈
    void Open(const std::string& name);
    void Open(const std::string& name,
              const std::vector<std::pair<std::string, std::string>>& attrs);
    void Close();    // </name>
    // <name .../>（text 为空）或 <name ...>text</name>（text 转义）
    void Leaf(const std::string& name, const std::string& text = std::string());
    void Leaf(const std::string& name,
              const std::vector<std::pair<std::string, std::string>>& attrs,
              const std::string& text = std::string());
    // 原文块：<![CDATA[text]]>（不转义 —— ST 源码里的 <、& 常见，转义反而难读）
    void Cdata(const std::string& text);
    void Comment(const std::string& text);

    std::string Str() const { return out_; }

private:
    void Indent();
    void MaybeBreakOpen();   // 已用 Leaf 语义开了空元素又来了子节点时补 ">"
    int indent_ = 2;
    int depth_ = 0;
    struct Frame {
        std::string name;
        bool open = false;       // ">" 已写出（有过子内容）
        bool hasText = false;    // 子内容是文本/CDATA：闭合时不缩进 —— 缩进字符
                                 // 会落进元素的 text，导出导入往返就不相等了
    };
    std::vector<Frame> stack_;
    std::string out_;
};

// 仅供诊断/单测使用
std::string EscapeText(const std::string& s);
std::string EscapeAttr(const std::string& s);

}  // namespace xml
}  // namespace ladderapp
