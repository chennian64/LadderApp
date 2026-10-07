// XmlLite 的实现：见头文件顶部的取舍说明。
// 解析器是单遍递归下降（栈代替真递归，深度只受内存限制）；生成器维护一个
// "未闭合开标签"栈，Leaf 语义（<a/>）与容器语义（<a>…</a>）在写出第一个
// 子内容时才分叉 —— 这样空元素保持 <a/> 的紧凑形态。
#include "ladderapp/common/XmlLite.hpp"

#include <cctype>

namespace ladderapp {
namespace xml {

namespace {

bool IsNameChar(unsigned char c) {
    return std::isalnum(c) || c == '_' || c == '-' || c == '.' || c == ':';
}
bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

// 五个预定义实体 + 数字字符引用（&#123; / &#x1A;）
bool DecodeEntities(const std::string& in, std::string& out, std::string& err,
                    std::size_t baseLine) {
    out.clear();
    out.reserve(in.size());
    for (std::size_t i = 0; i < in.size();) {
        if (in[i] != '&') {
            out += in[i++];
            continue;
        }
        const std::size_t semi = in.find(';', i);
        if (semi == std::string::npos || semi - i > 10) {
            err = "实体引用缺少 ';'（行 " + std::to_string(baseLine) + "）";
            return false;
        }
        const std::string ent = in.substr(i + 1, semi - i - 1);
        if (ent == "lt") out += '<';
        else if (ent == "gt") out += '>';
        else if (ent == "amp") out += '&';
        else if (ent == "quot") out += '"';
        else if (ent == "apos") out += '\'';
        else if (!ent.empty() && ent[0] == '#') {
            long code = 0;
            try {
                code = ent.size() > 2 && (ent[1] == 'x' || ent[1] == 'X')
                           ? std::stol(ent.substr(2), nullptr, 16)
                           : std::stol(ent.substr(1), nullptr, 10);
            } catch (...) {
                err = "非法字符引用 '&" + ent + ";'";
                return false;
            }
            // 只收 BMP 内的码点，按 UTF-8 编码（PLCopen 文本够用；代理对
            // 支持是解析器完整性的问题，这里明确拒绝而不是编出坏字节）
            if (code <= 0 || code > 0xFFFF) {
                err = "字符引用超出支持范围 '&" + ent + ";'";
                return false;
            }
            if (code < 0x80) {
                out += static_cast<char>(code);
            } else if (code < 0x800) {
                out += static_cast<char>(0xC0 | (code >> 6));
                out += static_cast<char>(0x80 | (code & 0x3F));
            } else {
                out += static_cast<char>(0xE0 | (code >> 12));
                out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                out += static_cast<char>(0x80 | (code & 0x3F));
            }
        } else {
            err = "未知实体 '&" + ent + ";'";
            return false;
        }
        i = semi + 1;
    }
    return true;
}

}  // namespace

const Node* Node::Child(const std::string& n) const {
    for (const auto& c : children)
        if (c.name == n) return &c;
    return nullptr;
}

std::vector<const Node*> Node::Children(const std::string& n) const {
    std::vector<const Node*> out;
    for (const auto& c : children)
        if (c.name == n) out.push_back(&c);
    return out;
}

std::string Node::Attr(const std::string& n, const std::string& dflt) const {
    for (const auto& a : attrs)
        if (a.first == n) return a.second;
    return dflt;
}

bool Node::HasAttr(const std::string& n) const {
    for (const auto& a : attrs)
        if (a.first == n) return true;
    return false;
}

bool Parse(const std::string& text, Node& root, std::string& err) {
    root = Node{};
    // 栈存的是**路径下标**而不是指针：children 是 vector，push_back 会重分配，
    // 存指针会在树长得深一点时变成悬垂指针（解引用即 0xC0000005）。
    // 深度浅（PLCopen ~8 层），每层按下标走一遍的代价可以忽略。
    std::vector<std::size_t> path;
    auto Cur = [&]() -> Node* {
        Node* n = &root;
        for (std::size_t idx : path) n = &n->children[idx];
        return n;
    };
    std::vector<std::string> openNames;   // 与 path 平行的开标签名（配对报错用）
    bool rootSet = false;                 // 根已设置（root.name 可能是任何值，不能
                                          // 拿它判 —— 空名已在解析时被拒）
    std::size_t line = 1;
    std::size_t i = 0;
    auto CountLine = [&](std::size_t upto) {
        for (std::size_t k = i; k < upto && k < text.size(); ++k)
            if (text[k] == '\n') ++line;
    };
    auto Fail = [&](const std::string& msg) {
        err = "XML 解析错误（行 " + std::to_string(line) + "）: " + msg;
        return false;
    };

    while (i < text.size()) {
        if (text[i] != '<') {
            // 元素文本：到下一个 '<'（由所在元素收）
            const std::size_t lt = text.find('<', i);
            const std::size_t end = lt == std::string::npos ? text.size() : lt;
            std::string raw = text.substr(i, end - i);
            CountLine(end);
            i = end;
            std::string decoded;
            if (!DecodeEntities(raw, decoded, err, line)) return Fail(err);
            // openNames 才是"当前有开元素"的标志 —— path 为空时 Cur() 恰是根
            //（根元素自己的文本也要收，不能拿 path 判）
            if (!openNames.empty() && !decoded.empty()) Cur()->text += decoded;
            continue;
        }
        // '<' 开头：标签 / 注释 / CDATA / PI
        if (text.compare(i, 4, "<!--") == 0) {
            const std::size_t e = text.find("-->", i + 4);
            if (e == std::string::npos) return Fail("注释未闭合");
            CountLine(e + 3);
            i = e + 3;
            continue;
        }
        if (text.compare(i, 9, "<![CDATA[") == 0) {
            const std::size_t e = text.find("]]>", i + 9);
            if (e == std::string::npos) return Fail("CDATA 未闭合");
            if (!openNames.empty()) Cur()->text += text.substr(i + 9, e - i - 9);
            CountLine(e + 3);
            i = e + 3;
            continue;
        }
        if (text.compare(i, 2, "<?") == 0 || text.compare(i, 2, "<!") == 0) {
            // PI / DOCTYPE：跳到 '>'
            const std::size_t e = text.find('>', i);
            if (e == std::string::npos) return Fail("指令未闭合");
            CountLine(e + 1);
            i = e + 1;
            continue;
        }
        // 普通标签
        const std::size_t gt = text.find('>', i);
        if (gt == std::string::npos) return Fail("标签未闭合");
        CountLine(gt + 1);
        std::string tag = text.substr(i + 1, gt - i - 1);
        i = gt + 1;
        if (!tag.empty() && tag[0] == '/') {
            // 结束标签：与栈顶配对。openNames 含根名而 path 不含 —— 根闭合时
            // path 必已为空，跳过 pop 才不会碰空 vector。
            const std::string nm = tag.substr(1);
            if (openNames.empty()) return Fail("多余的结束标签 </" + nm + ">");
            if (openNames.back() != nm)
                return Fail("结束标签 </" + nm + "> 与开标签 <" + openNames.back() +
                                "> 不匹配");
            openNames.pop_back();
            if (!path.empty()) path.pop_back();
            continue;
        }
        bool selfClose = false;
        if (!tag.empty() && tag.back() == '/') {
            selfClose = true;
            tag.pop_back();
        }
        // 解析标签名与属性
        std::size_t p = 0;
        while (p < tag.size() && !IsSpace(tag[p])) ++p;
        Node n;
        n.name = tag.substr(0, p);
        if (n.name.empty()) return Fail("空标签名");
        while (p < tag.size()) {
            while (p < tag.size() && IsSpace(tag[p])) ++p;
            if (p >= tag.size()) break;
            const std::size_t eq = tag.find('=', p);
            if (eq == std::string::npos)
                return Fail("属性缺少 '='（'" + tag.substr(p, 12) + "'）");
            std::string an = tag.substr(p, eq - p);
            while (!an.empty() && IsSpace(an.back())) an.pop_back();
            std::size_t q = eq + 1;
            while (q < tag.size() && IsSpace(tag[q])) ++q;
            if (q >= tag.size() || (tag[q] != '"' && tag[q] != '\''))
                return Fail("属性值需要引号（'" + an + "'）");
            const char quote = tag[q];
            const std::size_t qe = tag.find(quote, q + 1);
            if (qe == std::string::npos) return Fail("属性值引号未闭合（'" + an + "'）");
            std::string av, decoded;
            if (!DecodeEntities(tag.substr(q + 1, qe - q - 1), decoded, err, line))
                return Fail(err);
            av = decoded;
            n.attrs.emplace_back(an, av);
            p = qe + 1;
        }
        // 挂树。path 的语义是"从 root 到当前开元素每层的 children 下标"，所以
        // 根开标签后当前节点就是 root 本身，path 保持为空 —— 根已设置与否用
        // 独立的 rootSet 判断，path.empty() 区分不了这两件事。
        if (!rootSet) {
            root = std::move(n);
            rootSet = true;
            if (!selfClose) openNames.push_back(root.name);
        } else if (openNames.empty()) {
            return Fail("文档出现了第二个根元素 <" + n.name + ">");
        } else {
            Node* parent = Cur();
            parent->children.push_back(std::move(n));
            if (!selfClose) {
                path.push_back(parent->children.size() - 1);
                openNames.push_back(parent->children.back().name);
            }
        }
    }
    if (!openNames.empty()) return Fail("标签 <" + openNames.back() + "> 未闭合");
    if (root.name.empty()) return Fail("文档没有根元素");
    err.clear();
    return true;
}

// ---------- 生成 ----------

std::string EscapeText(const std::string& s) {
    std::string o;
    o.reserve(s.size());
    for (char c : s) {
        switch (c) {
        case '<': o += "&lt;"; break;
        case '>': o += "&gt;"; break;
        case '&': o += "&amp;"; break;
        default: o += c;
        }
    }
    return o;
}

std::string EscapeAttr(const std::string& s) {
    std::string o;
    o.reserve(s.size());
    for (char c : s) {
        switch (c) {
        case '<': o += "&lt;"; break;
        case '>': o += "&gt;"; break;
        case '&': o += "&amp;"; break;
        case '"': o += "&quot;"; break;
        case '\'': o += "&apos;"; break;
        default: o += c;
        }
    }
    return o;
}

void Writer::Indent() {
    out_ += '\n';
    out_.append(static_cast<std::size_t>(depth_ * indent_), ' ');
}

void Writer::MaybeBreakOpen() {
    if (!stack_.empty() && !stack_.back().open) {
        out_ += '>';
        stack_.back().open = true;
    }
}

void Writer::Header() { out_ += "<?xml version=\"1.0\" encoding=\"utf-8\"?>"; }

void Writer::Open(const std::string& name) { Open(name, {}); }

void Writer::Open(const std::string& name,
                  const std::vector<std::pair<std::string, std::string>>& attrs) {
    MaybeBreakOpen();
    Indent();
    out_ += '<' + name;
    for (const auto& a : attrs)
        if (!a.second.empty() || !a.first.empty())
            out_ += " " + a.first + "=\"" + EscapeAttr(a.second) + "\"";
    stack_.push_back({name, false});
    ++depth_;
}

void Writer::Close() {
    --depth_;
    Frame f = stack_.back();
    stack_.pop_back();
    if (!f.open) {
        out_ += "/>";                      // 没有子内容：收敛成空元素
    } else {
        if (!f.hasText) Indent();          // 文本容器闭合紧贴内容（不落缩进进 text）
        out_ += "</" + f.name + '>';
    }
}

void Writer::Leaf(const std::string& name, const std::string& text) {
    Leaf(name, {}, text);
}

void Writer::Leaf(const std::string& name,
                  const std::vector<std::pair<std::string, std::string>>& attrs,
                  const std::string& text) {
    MaybeBreakOpen();
    Indent();
    out_ += '<' + name;
    for (const auto& a : attrs)
        if (!a.second.empty() || !a.first.empty())
            out_ += " " + a.first + "=\"" + EscapeAttr(a.second) + "\"";
    if (text.empty()) {
        out_ += "/>";
    } else {
        out_ += '>' + EscapeText(text) + "</" + name + '>';
    }
}

void Writer::Cdata(const std::string& text) {
    MaybeBreakOpen();
    // 文本不缩进不换行：缩进字符会被解析器当成元素的 text，CDATA 往返就不等了
    stack_.back().hasText = true;
    out_ += "<![CDATA[" + text + "]]>";
}

void Writer::Comment(const std::string& text) {
    MaybeBreakOpen();
    Indent();
    out_ += "<!-- " + text + " -->";
}

}  // namespace xml
}  // namespace ladderapp
