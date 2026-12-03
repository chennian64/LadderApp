// IEC 61131-10（PLCopen TC6）导入导出的实现。映射约定见头文件；类型 XML 形态：
//   基本类型   <INT/>（BOOL..LWORD、REAL/LREAL、TIME/DATE/TOD/DT、CHAR/WCHAR）
//   字符串     <string length="80"/> / <wstring length="80"/>（无长度省略 length）
//   数组       <array><dimension lower="1" upper="3"/><baseType><INT/></baseType></array>
//   派生/其余  <derived name="T"/>（结构体/枚举/别名/FB 类型名）
#include "ladderapp/iec/PlcOpenXml.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <map>
#include <sstream>

#include "ladderapp/common/IrModel.hpp"   // ShortestRealText（实型常量导出文本）
#include "ladderapp/common/StDecl.hpp"    // ParseStDecls（ST POU 的接口在源码里）
#include "ladderapp/common/XmlLite.hpp"
#include "ladderapp/iec/FbdModel.hpp"
#include "ladderapp/iec/PlcOpenSfc.hpp"   // SFC 体的导入导出（IEC 61131-10）
#include "ladderapp/iec/PlcOpenLd.hpp"    // LD 体的导入导出（IEC 61131-10）

namespace ladderapp {
namespace {

using xml::Node;
using xml::Writer;

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// FBD 常量字面量文本 -> 模型：整数优先（**全串消费**才认——std::stoll 对
// "1.5" 会成功解析出前缀 "1"，不查已消费位置就把实型字面量静默截成整数），
// 失败再按实型（小数/指数形态）。"_" 数字分隔符先剥掉（1_000_000）。
// 与编辑器 FbdConstItem::EditProperties 的解析顺序同一条。
bool ParseFbdLiteral(const std::string& text, FbdNode* n) {
    std::string s = text;
    s.erase(std::remove(s.begin(), s.end(), '_'), s.end());
    if (s.empty()) return false;
    std::size_t pos = 0;
    try {
        const long long v = std::stoll(s, &pos, 0);
        if (pos == s.size()) {
            n->value = v;
            n->isReal = false;
            return true;
        }
    } catch (const std::exception&) {}
    pos = 0;
    try {
        const double d = std::stod(s, &pos);
        if (pos == s.size()) {
            n->realValue = d;
            n->isReal = true;
            return true;
        }
    } catch (const std::exception&) {}
    return false;
}

const char* const kBasicTypes[] = {
    "BOOL", "SINT", "USINT", "BYTE", "INT", "UINT", "WORD", "DINT", "UDINT",
    "DWORD", "LINT", "ULINT", "LWORD", "REAL", "LREAL", "TIME", "DATE", "TOD",
    "DT", "CHAR", "WCHAR",
};
bool IsBasicType(const std::string& t) {
    const std::string u = Lower(t);
    for (const char* b : kBasicTypes)
        if (u == Lower(b)) return true;
    return false;
}

// ---- 类型文本 <-> XML ----
// 维度段 "[1..3, 0..2]" -> [(1,3),(0,2)]；无 '[' 返回 false
bool ParseDims(const std::string& t, std::vector<std::pair<long long, long long>>& dims) {
    const std::size_t b = t.find('[');
    const std::size_t e = t.find(']', b == std::string::npos ? 0 : b);
    if (b == std::string::npos || e == std::string::npos) return false;
    std::string body = t.substr(b + 1, e - b - 1);
    std::size_t p = 0;
    while (p < body.size()) {
        const std::size_t comma = body.find(',', p);
        const std::size_t segEnd = comma == std::string::npos ? body.size() : comma;
        const std::string seg = body.substr(p, segEnd - p);
        const std::size_t dots = seg.find("..");
        if (dots == std::string::npos) return false;
        try {
            dims.emplace_back(std::stoll(seg.substr(0, dots)),
                              std::stoll(seg.substr(dots + 2)));
        } catch (const std::exception&) {
            return false;
        }
        if (segEnd == body.size()) break;
        p = segEnd + 1;
    }
    return !dims.empty();
}

void WriteTypeXml(Writer& w, const std::string& typeText) {
    const std::string u = Lower(typeText);
    if (IsBasicType(typeText)) {
        w.Leaf(typeText);   // <INT/>
        return;
    }
    // WSTRING 必须在 STRING 之前判：'WSTRING' 里有 'STRING' 子串
    if (u.rfind("wstring", 0) == 0 || u.rfind("string", 0) == 0) {
        const bool wide = u.rfind("wstring", 0) == 0;
        const std::size_t lb = typeText.find('[');
        std::vector<std::pair<std::string, std::string>> attrs;
        if (lb != std::string::npos) {
            const std::size_t rb = typeText.find(']', lb);
            if (rb != std::string::npos)
                attrs.push_back({"length", typeText.substr(lb + 1, rb - lb - 1)});
        }
        w.Leaf(wide ? "wstring" : "string", attrs);
        return;
    }
    if (u.rfind("array", 0) == 0) {
        std::vector<std::pair<long long, long long>> dims;
        std::string base = typeText;
        if (ParseDims(typeText, dims)) {
            const std::size_t of = typeText.find("OF");
            base = of == std::string::npos ? std::string()
                                           : typeText.substr(of + 2);
        }
        w.Open("array");
        for (const auto& d : dims) {
            char lo[24], hi[24];
            std::snprintf(lo, sizeof lo, "%lld", d.first);
            std::snprintf(hi, sizeof hi, "%lld", d.second);
            w.Leaf("dimension", {{"lower", lo}, {"upper", hi}});
        }
        if (base.empty()) {
            w.Leaf("derived", {{"name", "INT"}});   // 缺 OF：给个能让文件成立的兜底
        } else {
            w.Open("baseType");
            WriteTypeXml(w, base);
            w.Close();
        }
        w.Close();
        return;
    }
    w.Leaf("derived", {{"name", typeText}});
}

// <type> 子节点 -> 类型文本（WriteTypeXml 的逆）
std::string ReadTypeText(const Node& typeNode, PlcOpenResult& res) {
    if (typeNode.children.empty()) return {};
    const Node& t = typeNode.children.front();
    if (IsBasicType(t.name)) return t.name;
    if (Lower(t.name) == "string" || Lower(t.name) == "wstring") {
        const std::string len = t.Attr("length");
        const std::string base = Lower(t.name) == "wstring" ? "WSTRING" : "STRING";
        return len.empty() ? base : base + "[" + len + "]";
    }
    if (Lower(t.name) == "array") {
        std::string dimsTxt;
        for (const Node* d : t.Children("dimension")) {
            if (!dimsTxt.empty()) dimsTxt += ", ";
            dimsTxt += d->Attr("lower") + ".." + d->Attr("upper");
        }
        const Node* bt = t.Child("baseType");
        const std::string base = bt != nullptr ? ReadTypeText(*bt, res) : "INT";
        return "ARRAY[" + dimsTxt + "] OF " + base;
    }
    // derived 与一切认不出的元素：取 name 属性；没有就把元素名当类型名
    //（对 <derived name="T"/> 是正路，对陌生元素是保底 —— 比整条变量丢掉强）
    const std::string nm = t.Attr("name");
    if (nm.empty())
        res.warnings.push_back("类型 <" + t.name + "> 无法映射，按未知派生类型保留原文");
    return nm.empty() ? t.name : nm;
}

// ---- 变量 <-> XML ----
void WriteVarXml(Writer& w, const VarDecl& v) {
    std::vector<std::pair<std::string, std::string>> attrs{{"name", v.name}};
    if (!v.address.empty()) attrs.push_back({"address", v.address});
    w.Open("variable", attrs);
    w.Open("type");
    WriteTypeXml(w, v.type);
    w.Close();
    std::string init = v.initText;
    if (init.empty() && v.init != 0) init = std::to_string(v.init);
    if (!init.empty()) {
        w.Open("initialValue");
        w.Leaf("simpleValue", {{"value", init}});
        w.Close();
    }
    if (!v.comment.empty()) w.Leaf("documentation", v.comment);
    w.Close();
}

// cls/retain/persistent/constant 分桶键：PLCopen 把这些限定符挂在 var 组上，
// 我们是逐条声明 —— 同组的才进同一个 <xxVars retain="true">。
std::string PlcGroupOf(const std::string& cls) {
    const std::string c = Lower(cls);
    if (c == "var") return "localVars";
    if (c == "var_input") return "inputVars";
    if (c == "var_output") return "outputVars";
    if (c == "var_in_out") return "inOutVars";
    if (c == "var_temp") return "tempVars";
    if (c == "var_external") return "externalVars";
    if (c == "var_global") return "globalVars";
    return {};   // VAR_STAT / VAR_ACCESS / VAR_CONFIG：PLCopen 无对应
}

std::string ClsOfPlcGroup(const std::string& group) {
    const std::string g = Lower(group);
    if (g == "localvars") return "VAR";
    if (g == "inputvars") return "VAR_INPUT";
    if (g == "outputvars") return "VAR_OUTPUT";
    if (g == "inoutvars") return "VAR_IN_OUT";
    if (g == "tempvars") return "VAR_TEMP";
    if (g == "externalvars") return "VAR_EXTERNAL";
    if (g == "globalvars") return "VAR_GLOBAL";
    return {};
}

// 写一个 var 组（attrs 带 retain/persistent/constant）
void WriteVarGroup(Writer& w, const std::string& group,
                   const std::vector<std::pair<std::string, std::string>>& attrs,
                   const std::vector<const VarDecl*>& vars) {
    if (vars.empty()) return;
    w.Open(group, attrs);
    for (const VarDecl* v : vars) WriteVarXml(w, *v);
    w.Close();
}

// 分桶并写出 var 组（**不带** interface 壳）：POU interface 与 resource 级
// globalVars 共用 —— PLCopen 里 globalVars 挂在 resource 直下，不包 interface。
void WriteVarBuckets(Writer& w, const std::vector<VarDecl>& vars, PlcOpenResult& res) {
    // (group, retain, persistent, constant) -> 组员。保持声明序。
    std::vector<std::string> order;
    std::vector<std::vector<const VarDecl*>> buckets;
    for (const auto& v : vars) {
        const std::string g = PlcGroupOf(v.cls);
        if (g.empty()) {
            res.warnings.push_back("变量 '" + v.name + "' 的声明段 '" + v.cls +
                                   "' 无 PLCopen 对应，导出时跳过");
            continue;
        }
        const std::string key = g + (v.retain ? "|R" : "") + (v.persistent ? "|P" : "") +
                                (v.constant ? "|C" : "");
        std::size_t idx = 0;
        for (; idx < order.size(); ++idx)
            if (order[idx] == key) break;
        if (idx == order.size()) {
            order.push_back(key);
            buckets.emplace_back();
        }
        buckets[idx].push_back(&v);
    }
    for (std::size_t i = 0; i < order.size(); ++i) {
        const std::string key = order[i];
        const std::string group = key.substr(0, key.find('|'));
        std::vector<std::pair<std::string, std::string>> attrs;
        if (key.find("|R") != std::string::npos) attrs.push_back({"retain", "true"});
        if (key.find("|P") != std::string::npos) attrs.push_back({"persistent", "true"});
        if (key.find("|C") != std::string::npos) attrs.push_back({"constant", "true"});
        WriteVarGroup(w, group, attrs, buckets[i]);
    }
}

void WriteInterface(Writer& w, const std::vector<VarDecl>& vars,
                    PlcOpenResult& res) {
    w.Open("interface");
    WriteVarBuckets(w, vars, res);
    w.Close();
}

void ReadVarGroup(const Node& group, std::vector<VarDecl>& out,
                  const std::string& fallbackCls, PlcOpenResult& res) {
    const std::string cls = ClsOfPlcGroup(group.name);
    const bool retain = Lower(group.Attr("retain")) == "true";
    const bool persistent = Lower(group.Attr("persistent")) == "true";
    const bool constant = Lower(group.Attr("constant")) == "true";
    (void)fallbackCls;
    for (const Node* vn : group.Children("variable")) {
        VarDecl v;
        v.name = vn->Attr("name");
        v.address = vn->Attr("address");
        v.cls = cls.empty() ? "VAR" : cls;
        v.retain = retain;
        v.persistent = persistent;
        v.constant = constant;
        if (const Node* ty = vn->Child("type")) v.type = ReadTypeText(*ty, res);
        if (const Node* iv = vn->Child("initialValue"))
            if (const Node* sv = iv->Child("simpleValue")) {
                const std::string val = sv->Attr("value");
                try {
                    std::size_t used = 0;
                    const long long n = std::stoll(val, &used);
                    if (used == val.size()) v.init = n; else v.initText = val;
                } catch (const std::exception&) {
                    v.initText = val;   // 非纯数字（枚举限定/字符串/布尔）存原文
                }
            }
        if (const Node* doc = vn->Child("documentation")) v.comment = doc->text;
        if (v.name.empty()) {
            res.warnings.push_back("变量缺少 name 属性，跳过");
            continue;
        }
        out.push_back(std::move(v));
    }
}

void ReadInterface(const Node& iface, std::vector<VarDecl>& out, PlcOpenResult& res) {
    static const char* const kGroups[] = {"localVars",   "inputVars", "outputVars",
                                          "inOutVars",   "tempVars",  "externalVars",
                                          "globalVars"};
    for (const char* g : kGroups)
        for (const Node* n : iface.Children(g)) ReadVarGroup(*n, out, "VAR", res);
}

// ---- POU ----
const char* PouTypeText(PouKind k) {
    switch (k) {
    case PouKind::Program: return "program";
    case PouKind::FunctionBlock: return "functionBlock";
    case PouKind::Function: return "function";
    }
    return "program";
}

bool ParsePouType(const std::string& s, PouKind& out) {
    const std::string u = Lower(s);
    if (u == "program") { out = PouKind::Program; return true; }
    if (u == "functionblock" || u == "fb") { out = PouKind::FunctionBlock; return true; }
    if (u == "function") { out = PouKind::Function; return true; }
    return false;
}

const char* BodyTagOf(PouLanguage l) {
    switch (l) {
    case PouLanguage::St: return "ST";
    case PouLanguage::Il: return "IL";
    case PouLanguage::Fbd: return "FBD";
    case PouLanguage::Ld: return "LD";
    case PouLanguage::Sfc: return "SFC";
    case PouLanguage::Ir: return "IR";
    }
    return "ST";
}

// ST/IL 源码的 xhtml 容器（PLCopen 约定 body 文本住在 xhtml 命名空间里）
void WriteBodyText(Writer& w, const char* tag, const std::string& text) {
    // ppx:formattedText 要求正有一个 xhtml 命名空间的子元素。用 <xhtml:p> 而不是
    // 裸 <xhtml>：后者落在 <project> 声明的默认命名空间（plcopen）里，schema 不收。
    w.Open(tag);
    w.Open("xhtml:p", {{"xmlns:xhtml", "http://www.w3.org/1999/xhtml"}});
    w.Cdata(text);
    w.Close();
    w.Close();
}
// formattedText 正文：新写的是 <xhtml:p>，老档/第三方文件可能写裸 <xhtml>，
// 两者都收（读侧的回退只影响自家老文件，不影响导出）。
std::string ReadFmtBody(const Node& b) {
    const Node* x = b.Child("xhtml:p");
    if (x == nullptr) x = b.Child("xhtml");
    return x != nullptr ? x->text : b.text;
}

// ---- FBD 图 <-> XML ----

// Variable-class normalization (same semantics as VarClsOf in
// editor/EditorWindow.cpp: "VAR_INPUT" -> "INPUT", both spellings are accepted
// when writing the declaration table).
std::string ClsNorm(const std::string& cls) {
    std::string s;
    s.reserve(cls.size());
    for (char c : cls) s += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (s.size() >= 4 && s.compare(0, 4, "VAR_") == 0) s = s.substr(4);
    return s;
}

// POU name (lowercase) -> pins. The criteria are copied from the compile side
// / editor FillInterfaceFromVars (editor/EditorWindow.cpp:407): an FB takes
// VAR_INPUT/VAR_OUTPUT/VAR_IN_OUT; a FUNCTION's formal-parameter domain is all
// three classes (in declaration order, same as the editor's varDecls), and the
// return value is the variable named after the POU. Everything goes through
// FbdPinsFromIface - argument-for-argument identical to the FbdCompiler call
// that assembles call-block pins.
// The export side uses it to write real pin names for non-built-in blocks (POU
// calls). Interface source of truth: IL/FBD/SFC/LD POUs keep it in `vars`; an
// ST POU declares it in the source text (vars stays empty), so we parse the
// text with ParseStDecls. That is the same priority the editor uses
// (localVarNamesOf: ST -> source, others -> vars); without it an ST FB called
// from an FBD graph would export blocks with no pin names at all.
std::map<std::string, FbdPouPins> BuildPouPinMap(const ProjectDoc& doc) {
    std::map<std::string, FbdPouPins> map;
    for (const auto& p : doc.pous) {
        // only FB/FUNCTION can be called as blocks; INTERFACE is a compile-time
        // contract with no implementation, so it is not a callable block either.
        if (p.kind == PouKind::Program || p.kind == PouKind::Interface) continue;
        const bool isFunc = (p.kind == PouKind::Function);
        const std::vector<VarDecl>* decls = &p.vars;
        std::vector<VarDecl> parsed;
        if (p.language == PouLanguage::St && p.vars.empty()) {
            parsed = ParseStDecls(p.text).vars;
            decls = &parsed;
        }
        std::string ret;
        if (isFunc)
            for (const auto& v : *decls)
                if (Lower(v.name) == Lower(p.name)) { ret = v.name; break; }
        std::vector<std::string> in, out, io;
        for (const auto& v : *decls) {
            if (v.cls.empty()) continue;
            if (!ret.empty() && v.name == ret) continue;   // the return value does not take a formal-parameter slot
            const std::string c = ClsNorm(v.cls);
            if (isFunc) {
                if (c == "INPUT" || c == "OUTPUT" || c == "IN_OUT")
                    in.push_back(v.name);
            } else if (c == "INPUT") {
                in.push_back(v.name);
            } else if (c == "OUTPUT") {
                out.push_back(v.name);
            } else if (c == "IN_OUT") {
                io.push_back(v.name);
            }
        }
        map[Lower(p.name)] = FbdPinsFromIface(in, out, io, ret, isFunc);
    }
    return map;
}

// Block pin resolution: built-in blocks use the built-in table; a type absent
// from it means a POU call, resolved via the document-derived pin map.
std::vector<std::string> ResolveInputPins(const std::string& type,
                                          const std::map<std::string, FbdPouPins>& pouPins) {
    std::vector<std::string> pins = FbdInputPins(type);
    if (!pins.empty()) return pins;
    const auto it = pouPins.find(Lower(type));
    return it != pouPins.end() ? it->second.in : pins;
}
std::vector<std::string> ResolveOutputPins(const std::string& type,
                                           const std::map<std::string, FbdPouPins>& pouPins) {
    std::vector<std::string> pins = FbdOutputPins(type);
    if (!pins.empty()) return pins;
    const auto it = pouPins.find(Lower(type));
    return it != pouPins.end() ? it->second.out : pins;
}

// connection element: refLocalId plus an optional pin modifier. mod (N invert
// / S / R / P / F) is the editor's pin modifier; the PLCopen connection element
// has no attribute for it - write it as an extension attribute: readers that do
// not know it will ignore it (semantics degrade to "no modifier", never worse),
// our import side reads it back, so round trips keep the information.
void WriteConnection(Writer& w, const FbdEdge& e, const std::string& fromPinName = std::string()) {
    std::vector<std::pair<std::string, std::string>> attrs{{"refLocalId", e.from}};
    if (!fromPinName.empty()) attrs.push_back({"formalParameter", fromPinName});
    if (!e.mod.empty()) attrs.push_back({"mod", e.mod});
    w.Leaf("connection", attrs);
}

void WriteFbdBody(Writer& w, const FbdGraph& g,
                  const std::map<std::string, FbdPouPins>& pouPins) {
    w.Open("FBD");
    std::map<std::string, std::vector<std::string>> blockOutPins;
    for (const auto& n : g.nodes) {
        if (n.kind == "block")
            blockOutPins[n.id] = ResolveOutputPins(n.blockType, pouPins);
    }
    auto fromPinNameOf = [&](const FbdEdge& e) -> std::string {
        const auto it = blockOutPins.find(e.from);
        if (it == blockOutPins.end()) return std::string();
        if (e.fromPin >= 0 && static_cast<std::size_t>(e.fromPin) < it->second.size())
            return it->second[static_cast<std::size_t>(e.fromPin)];
        return std::string();
    };
    auto pos = [&](Writer& w2, double x, double y) {
        char xs[24], ys[24];
        std::snprintf(xs, sizeof xs, "%.0f", x);
        std::snprintf(ys, sizeof ys, "%.0f", y);
        w2.Leaf("position", {{"x", xs}, {"y", ys}});
    };
    for (const auto& n : g.nodes) {
        if (n.kind == "block") {
            std::vector<std::pair<std::string, std::string>> attrs{
                {"localId", n.id}, {"typeName", n.blockType}};
            if (!n.label.empty()) attrs.push_back({"instanceName", n.label});
            w.Open("block", attrs);
            pos(w, n.x, n.y);
            const auto inPins = ResolveInputPins(n.blockType, pouPins);
            const auto outPins = ResolveOutputPins(n.blockType, pouPins);
            w.Open("inputVariables");
            for (std::size_t i = 0; i < inPins.size(); ++i) {
                w.Open("variable", {{"formalParameter", inPins[i]}});
                w.Open("connectionPointIn");
                for (const auto& e : g.edges)
                    if (e.to == n.id && e.toPin == static_cast<int>(i))
                        WriteConnection(w, e, fromPinNameOf(e));
                w.Close();
                w.Close();
            }
            w.Close();
            w.Open("outputVariables");
            for (const auto& p : outPins) {
                w.Open("variable", {{"formalParameter", p}});
                w.Leaf("connectionPointOut", std::vector<std::pair<std::string, std::string>>{});
                w.Close();
            }
            w.Close();
            w.Close();
        } else if (n.kind == "var") {
            w.Open("inVariable", {{"localId", n.id}});
            pos(w, n.x, n.y);
            w.Leaf("expression", n.label);
            w.Close();
        } else if (n.kind == "out") {
            // fbdObjects 的 outVariable 子元素顺序是**固定的**：
            // position, connectionPointIn(minOccurs=0), expression(必填), addData,
            // documentation。表达式写在连线之前 —— 反过来的话按 schema 校验的
            // 阅读器会直接拒收整个文件。
            w.Open("outVariable", {{"localId", n.id}});
            pos(w, n.x, n.y);
            w.Open("connectionPointIn");
            for (const auto& e : g.edges)
                if (e.to == n.id)
                    WriteConnection(w, e, fromPinNameOf(e));
            w.Close();
            w.Leaf("expression", n.label);
            w.Close();
        } else if (n.kind == "const") {
            w.Open("inVariable", {{"localId", n.id}});
            pos(w, n.x, n.y);
            // 实型字面量导出为带小数/指数形态的文本（回读侧按"整数优先、实型
            // 兜底"解析成 realValue/isReal；见 ParseFbdLiteral）。
            w.Leaf("expression", n.isReal ? ShortestRealText(n.realValue)
                                          : std::to_string(n.value));
            w.Close();
        }
    }
    w.Close();
}

bool ReadFbdBody(const Node& fbd, FbdGraph& g, PlcOpenResult& res) {
    auto idOf = [](const Node& n) { return n.Attr("localId"); };
    // connection@mod read path: validates against the SAME name list as the JSON side (FbdModel.cpp's
    // edges[].mod). Only the handling differs: in our own project files "mod":"X" means hand-edited
    // corruption and the whole load must fail; in foreign PLCopen files one bad modifier must not kill
    // the import -- but it cannot be taken at face value either. Dropping it must be reported, or the
    // canvas simply shows nothing until FbdCompiler's syntax check complains, and users cannot tell
    // the junk came in with the import.
    auto readMod = [&res](const Node& c, const std::string& where) -> std::string {
        const std::string m = c.Attr("mod");
        if (m.empty()) return m;
        if (!FbdValidMod(m)) {
            res.warnings.push_back(where + ": 非法引脚修饰 '" + m +
                                   "'（合法：N/S/R/P/F，空=无），已按无修饰导入");
            return std::string();
        }
        return m;
    };
    // 记录每个 block 在 XML outputVariables 里声明的输出脚顺序（用于用户 FB 等
    // 不在内置 FbdOutputPins 表中的块反查 fromPin），以及每条边的源输出脚名。
    std::map<std::string, std::vector<std::string>> xmlOutPinsByBlockId;
    std::vector<std::string> edgeFromPinNames;
    for (const Node* b : fbd.Children("block")) {
        FbdNode n;
        n.id = idOf(*b);
        n.kind = "block";
        n.blockType = b->Attr("typeName");
        n.label = b->Attr("instanceName");
        if (const Node* p = b->Child("position")) {
            try {
                n.x = std::stod(p->Attr("x"));
                n.y = std::stod(p->Attr("y"));
            } catch (const std::exception&) {}
        }
        if (const Node* ovs = b->Child("outputVariables")) {
            std::vector<std::string> opins;
            for (const Node* v : ovs->Children("variable"))
                opins.push_back(v->Attr("formalParameter"));
            xmlOutPinsByBlockId[n.id] = std::move(opins);
        }
        // Input edges: <variable formalParameter> -> toPin;
        // <connection refLocalId, formalParameter> -> from, fromPin.
        // Name match first (built-in pin names); when it fails, fall back to the
        // **inputVariables order** - in PLCopen the variable order is the pin
        // order, and POU-call pins are not in the built-in table; without the
        // fallback all of their wires would pile up on pin 0.
        const auto inPins = FbdInputPins(n.blockType);
        if (const Node* ivs = b->Child("inputVariables")) {
            std::size_t k = 0;
            for (const Node* v : ivs->Children("variable")) {
                const std::string inFp = v->Attr("formalParameter");
                if (const Node* cp = v->Child("connectionPointIn"))
                    for (const Node* c : cp->Children("connection")) {
                        int pin = -1;
                        for (std::size_t i = 0; i < inPins.size(); ++i)
                            if (Lower(inPins[i]) == Lower(inFp)) {
                                pin = static_cast<int>(i);
                                break;
                            }
                        if (pin < 0) pin = static_cast<int>(k);
                        FbdEdge e;
                        e.from = c->Attr("refLocalId");
                        e.to = n.id;
                        e.toPin = pin;
                        e.mod = readMod(*c, "block " + n.id + " 输入连线");
                        g.edges.push_back(e);
                        edgeFromPinNames.push_back(c->Attr("formalParameter"));
                    }
                ++k;
            }
        }
        g.nodes.push_back(std::move(n));
    }
    for (const Node* b : fbd.Children("inVariable")) {
        FbdNode n;
        n.id = idOf(*b);
        n.kind = "var";
        const Node* ex = b->Child("expression");
        if (ex != nullptr) {
            if (!ex->children.empty()) {
                // <expression><simpleValue value="3"/></expression> 形态（字面量）：
                // 数值 -> const（整数或实型），非数值 -> 变量名
                const std::string raw = ex->children.front().Attr("value");
                FbdNode lit;
                if (ParseFbdLiteral(raw, &lit)) {
                    n.kind = "const";
                    n.value = lit.value;
                    n.realValue = lit.realValue;
                    n.isReal = lit.isReal;
                } else {
                    n.kind = "var";
                    n.label = raw;
                }
            } else {
                n.label = ex->text;
            }
        }
        if (n.label.empty() && n.kind == "var") {
            res.warnings.push_back("inVariable '" + n.id + "' 没有表达式，跳过");
            continue;
        }
        if (const Node* p = b->Child("position")) {
            try {
                n.x = std::stod(p->Attr("x"));
                n.y = std::stod(p->Attr("y"));
            } catch (const std::exception&) {}
        }
        g.nodes.push_back(std::move(n));
    }
    for (const Node* b : fbd.Children("outVariable")) {
        FbdNode n;
        n.id = idOf(*b);
        n.kind = "out";
        if (const Node* ex = b->Child("expression")) n.label = ex->text;
        if (const Node* cp = b->Child("connectionPointIn"))
            for (const Node* c : cp->Children("connection")) {
                FbdEdge e;
                e.from = c->Attr("refLocalId");
                e.to = n.id;
                e.mod = readMod(*c, "outVariable " + n.id + " 输入连线");
                g.edges.push_back(e);
                edgeFromPinNames.push_back(c->Attr("formalParameter"));
            }
        if (n.label.empty()) {
            res.warnings.push_back("outVariable '" + n.id + "' 没有表达式，跳过");
            continue;
        }
        if (const Node* p = b->Child("position")) {
            try {
                n.x = std::stod(p->Attr("x"));
                n.y = std::stod(p->Attr("y"));
            } catch (const std::exception&) {}
        }
        g.nodes.push_back(std::move(n));
    }
    // 二遍回填每条边的 fromPin：按生产者块的内置输出脚表或 XML outputVariables 顺序匹配
    // <connection formalParameter="..."/>，保留 TON.ET / CTU.CV / 多输出用户 FB 的真实引脚。
    std::map<std::string, std::string> blockTypeById;
    for (const auto& n : g.nodes)
        if (n.kind == "block") blockTypeById[n.id] = n.blockType;
    for (std::size_t ei = 0; ei < g.edges.size() && ei < edgeFromPinNames.size(); ++ei) {
        const std::string& outFp = edgeFromPinNames[ei];
        if (outFp.empty()) continue;
        FbdEdge& e = g.edges[ei];
        const auto btIt = blockTypeById.find(e.from);
        if (btIt == blockTypeById.end()) continue;
        std::vector<std::string> outPins = FbdOutputPins(btIt->second);
        if (outPins.empty()) {
            const auto xmlIt = xmlOutPinsByBlockId.find(e.from);
            if (xmlIt != xmlOutPinsByBlockId.end()) outPins = xmlIt->second;
        }
        for (std::size_t i = 0; i < outPins.size(); ++i) {
            if (Lower(outPins[i]) == Lower(outFp)) {
                e.fromPin = static_cast<int>(i);
                break;
            }
        }
    }
    return true;
}

// 文本容器的首尾排版空白（Writer 给 CDATA 补的缩进在 CDATA **外**，解析时落进
// 元素 text 的首尾）—— 导入时修掉，源码本体原样保留。
std::string TrimPad(const std::string& s) {
    std::size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' ||
                     s[e - 1] == '\n'))
        --e;
    return s.substr(b, e - b);
}

std::string NowIso() {
    std::time_t t = std::time(nullptr);
    std::tm tmv{};
#ifdef _WIN32
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y-%m-%dT%H:%M:%S", &tmv);
    return buf;
}

// "T#1000us" / "T#2ms" / "T#1s" -> 微秒；不认识返回 false
bool ParseDurationUs(const std::string& s, long long& us) {
    std::string u = Lower(s);
    if (u.rfind("t#", 0) == 0) u = u.substr(2);
    else if (u.rfind("pt", 0) == 0) u = u.substr(2);
    else return false;
    std::size_t i = 0;
    while (i < u.size() && (std::isdigit(static_cast<unsigned char>(u[i])) || u[i] == '.'))
        ++i;
    if (i == 0 || i >= u.size()) return false;
    const double v = std::atof(u.substr(0, i).c_str());
    const std::string unit = u.substr(i);
    if (unit == "us" || unit == "µs") us = static_cast<long long>(v);
    else if (unit == "ms") us = static_cast<long long>(v * 1000);
    else if (unit == "s") us = static_cast<long long>(v * 1000000);
    else return false;
    return true;
}

std::string DurationTextUs(long long us) {
    if (us % 1000 != 0) return "T#" + std::to_string(us) + "us";
    if (us % 1000000 != 0) return "T#" + std::to_string(us / 1000) + "ms";
    return "T#" + std::to_string(us / 1000000) + "s";
}

bool ReadFileText(const std::string& path, std::string& out, std::string& err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        err = "打不开文件: " + path;
        return false;
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

}  // namespace

// ===========================================================================
// 导出
// ===========================================================================
bool ExportPlcOpenXml(const ProjectDoc& doc, const std::string& projectName,
                      std::string& xmlOut, PlcOpenResult& result, std::string& err) {
    xmlOut.clear();
    err.clear();
    result.warnings.clear();
    Writer w;
    w.Header();
    w.Open("project", {{"xmlns", "http://www.plcopen.org/xml/tc6_0201"},
                       {"xmlns:xhtml", "http://www.w3.org/1999/xhtml"}});
    w.Open("fileHeader");
    w.Leaf("companyName", "LadderApp");
    w.Leaf("productName", "LadderApp");
    w.Leaf("productVersion", "1.0");
    w.Leaf("creationDateTime", NowIso());
    w.Close();
    w.Open("contentHeader", {{"name", projectName}});
    w.Open("coordinateInfo");
    w.Leaf("pageSize", {{"x", "21000"}, {"y", "29700"}});
    w.Close();
    w.Close();

    // ---- instances：任务 + 全局变量 ----
    w.Open("instances");
    w.Open("configurations");
    w.Open("configuration", {{"name", "config"}});
    w.Open("resource", {{"name", "resource"}});
    if (!doc.globals.empty()) {
        std::vector<VarDecl> globals = doc.globals;
        for (auto& g : globals) g.cls = "VAR_GLOBAL";
        WriteVarBuckets(w, globals, result);   // resource 直下（PLCopen 语义）
    }
    for (const auto& t : doc.tasks) {
        std::vector<std::pair<std::string, std::string>> attrs{{"name", t.name}};
        if (t.intervalUs > 0)
            attrs.push_back({"interval", DurationTextUs(t.intervalUs)});
        attrs.push_back({"priority", std::to_string(t.priority)});
        w.Open("task", attrs);
        for (const auto& p : t.pous)
            w.Leaf("pouInstance", {{"name", p}, {"typeName", p}});
        w.Close();
    }
    w.Close();   // resource
    w.Close();   // configuration
    w.Close();   // configurations
    w.Close();   // instances

    // ---- types：dataTypes（stTypes 走 addData）+ pous ----
    w.Open("types");
    w.Open("dataTypes");
    if (!doc.stTypes.empty()) {
        // 厂商扩展点：TYPE...END_TYPE 是文本，拆成结构化 derivedType 属于
        // 另一个里程碑；addData 在规范里就是干这个的（不认识的读者丢弃）
        w.Open("addData");
        w.Open("data", {{"name", "ladderapp-stTypes"}, {"handleUnknown", "discard"}});
        w.Cdata(doc.stTypes);
        w.Close();
        w.Close();
    }
    w.Close();   // dataTypes
    w.Open("pous");
    // POU-call pin map (built once for the whole export; see the criteria note
    // on BuildPouPinMap)
    const auto pouPins = BuildPouPinMap(doc);
    for (const auto& p : doc.pous) {
        // INTERFACE 在 PLCopen（IEC 61131-10）交换格式里没有对应表示：schema 的
        // pouType 只有 program / functionBlock / function。如实报"未导出"比悄悄按
        // program 导出去强 —— 后者再导入回来就变成一个空程序，用户完全看不出丢了东西。
        if (p.kind == PouKind::Interface) {
            result.warnings.push_back(
                "POU '" + p.name + "'（INTERFACE）在 PLCopen 交换格式里没有对应表示，"
                "未导出 —— 请用 .ldproj 保存完整工程");
            continue;
        }
        if (p.language == PouLanguage::Ir) {
            result.warnings.push_back(
                "POU '" + p.name + "'（IR，无源码的编译产物）不支持 PLCopen 交换，"
                "未导出 —— 请用 .ldproj 保存完整工程");
            continue;
        }
        // CFC（连续功能图）在 IEC 61131-10 / PLCopen TC6 里**没有对应图元**：
        // schema 的 body 只收 ST/IL/FBD/LD/SFC。对侧 CODESYS 也没有 CFC↔FBD 转换器
        // （refs/codesys-cfc 全树无 converter），故没有可照抄的降级口径。
        // 这里的取舍与 INTERFACE/IR 同一条：**如实拒绝**比降级出去强 —— 无论是
        // 导成空 body（再导入变成一个看不出丢了东西的空 POU）还是硬塞进 FBD
        // （会静默丢页/网标/反馈环/选择器·合成器），都是"看着成功其实错了"的事故源。
        if (p.language == PouLanguage::Cfc) {
            result.warnings.push_back(
                "POU '" + p.name + "'（CFC）在 PLCopen 交换格式里没有对应图元，"
                "未导出 —— 请用 .ldproj 保存完整工程");
            continue;
        }
        w.Open("pou", {{"name", p.name}, {"pouType", PouTypeText(p.kind)}});
        // interface：LD/IL/FBD/SFC 的声明表在 vars；ST 的声明长在源码里（不拆）
        if (p.language != PouLanguage::St && !p.vars.empty())
            WriteInterface(w, p.vars, result);
        // SFC：命名动作体住在 POU 级 <actions>（schema 的 pou 序列：interface →
        // actions → transitions → body），图元里的 <actionBlock> 只按名引用。
        SfcChart sfcChart;
        if (p.language == PouLanguage::Sfc) {
            std::string jerr;
            if (!SfcFromJson(p.sfc, sfcChart, jerr) && !jerr.empty())
                result.warnings.push_back("POU '" + p.name + "' 的 SFC 数据读不出来（" +
                                          jerr + "），body 为空");
            WriteSfcActions(w, sfcChart, result);
        }
        w.Open("body");
        if (p.language == PouLanguage::St || p.language == PouLanguage::Il) {
            WriteBodyText(w, BodyTagOf(p.language), p.text);
        } else if (p.language == PouLanguage::Fbd) {
            FbdGraph g;
            std::string jerr;
            if (!FbdFromJson(p.fbd, g, jerr) && !jerr.empty())
                result.warnings.push_back("POU '" + p.name + "' 的 FBD 数据读不出来（" +
                                          jerr + "），body 为空");
            WriteFbdBody(w, g, pouPins);
        } else if (p.language == PouLanguage::Sfc) {
            WriteSfcBody(w, sfcChart, result);
        } else if (p.language == PouLanguage::Ld) {
            WriteLdBody(w, p.ladder, result);
        }
        w.Close();   // body
        w.Close();   // pou
    }
    w.Close();   // pous
    w.Close();   // types
    w.Close();   // project

    xmlOut = w.Str();
    return true;
}

bool ExportPlcOpenXmlFile(const ProjectDoc& doc, const std::string& projectName,
                          const std::string& path, PlcOpenResult& result,
                          std::string& err) {
    std::string xml;
    if (!ExportPlcOpenXml(doc, projectName, xml, result, err)) return false;
    std::ofstream f(path, std::ios::binary);
    if (!f) {
        err = "写不了文件: " + path;
        return false;
    }
    f.write(xml.data(), static_cast<std::streamsize>(xml.size()));
    return true;
}

// ===========================================================================
// 导入
// ===========================================================================
bool ImportPlcOpenXml(const std::string& xmlText, ProjectDoc& doc,
                      PlcOpenResult& result, std::string& err) {
    Node root;
    if (!xml::Parse(xmlText, root, err)) return false;
    if (Lower(root.name) != "project") {
        err = "根元素是 <" + root.name + ">，期望 <project>（PLCopen TC6）";
        return false;
    }
    result.warnings.clear();

    // ---- types：POU 与 dataTypes(addData) ----
    if (const Node* types = root.Child("types")) {
        if (const Node* dts = types->Child("dataTypes")) {
            if (const Node* ad = dts->Child("addData"))
                for (const Node* d : ad->Children("data"))
                    if (d->Attr("name") == "ladderapp-stTypes" && doc.stTypes.empty())
                        doc.stTypes = d->text;
        }
        if (const Node* pous = types->Child("pous"))
            for (const Node* pn : pous->Children("pou")) {
                PouDoc p;
                p.name = pn->Attr("name");
                if (p.name.empty()) {
                    result.warnings.push_back("POU 缺少 name 属性，跳过");
                    continue;
                }
                if (!ParsePouType(pn->Attr("pouType", "program"), p.kind)) {
                    result.warnings.push_back(
                        "POU '" + p.name + "' 的 pouType '" + pn->Attr("pouType") +
                        "' 不认识，按 PROGRAM 导入");
                    p.kind = PouKind::Program;
                }
                bool have = false;
                for (const auto& ex : doc.pous)
                    if (ex.name == p.name) { have = true; break; }
                if (have) {
                    result.warnings.push_back("POU '" + p.name +
                                              "' 已存在，跳过导入");
                    continue;
                }
                if (const Node* iface = pn->Child("interface"))
                    ReadInterface(*iface, p.vars, result);
                if (const Node* body = pn->Child("body")) {
                    if (!body->children.empty()) {
                        const Node& b = body->children.front();
                        const std::string tag = Lower(b.name);
                        if (tag == "st") {
                            p.language = PouLanguage::St;
                        } else if (tag == "il") {
                            p.language = PouLanguage::Il;
                        } else if (tag == "fbd") {
                            p.language = PouLanguage::Fbd;
                        } else if (tag == "sfc") {
                            p.language = PouLanguage::Sfc;
                        } else if (tag == "ld") {
                            p.language = PouLanguage::Ld;
                        } else {
                            result.warnings.push_back("POU '" + p.name +
                                                      "' 的 body 类型 <" + b.name +
                                                      "> 不认识，跳过");
                            continue;
                        }
                        if (p.language == PouLanguage::Fbd) {
                            FbdGraph g;
                            ReadFbdBody(b, g, result);
                            p.fbd = FbdToJson(g);
                        } else if (p.language == PouLanguage::Sfc) {
                            SfcChart chart;
                            ReadSfcBody(b, chart, result);
                            if (const Node* acts = pn->Child("actions"))
                                ReadSfcActions(*acts, chart, result);
                            p.sfc = SfcToJson(chart);
                        } else if (p.language == PouLanguage::Ld) {
                            // LD 的骨架扩展挂在 body 级 addData 上，所以传 body
                            nlohmann::json ladder;
                            ReadLdBody(*body, ladder, result);
                            p.ladder = ladder;
                        } else {
                            // ST/IL：formattedText 容器里的文本（CDATA 已拼进 text）。
                            // Writer 的文本容器不落缩进，所以这里就是源码本体；
                            // 第三方文件的排版空白用 TrimPad 宽容收下。
                            p.text = ReadFmtBody(b);
                        }
                    }
                }
                doc.pous.push_back(std::move(p));
            }
    }

    // ---- instances：任务 + 全局变量 ----
    const Node* cfgRoot = nullptr;
    if (const Node* ins = root.Child("instances"))
        if (const Node* cfgs = ins->Child("configurations"))
            cfgRoot = cfgs->Child("configuration");
    if (cfgRoot != nullptr) {
        const Node* res = cfgRoot->Child("resource");
        if (res == nullptr) res = cfgRoot;   // 有的文件把 globalVars/task 挂 configuration 直下
        for (const char* g : {"globalVars"})
            for (const Node* gv : res->Children(g)) ReadVarGroup(*gv, doc.globals, "VAR_GLOBAL", result);
        for (const Node* tn : res->Children("task")) {
            TaskConfig t;
            t.name = tn->Attr("name");
            if (tn->HasAttr("interval")) {
                long long us = 0;
                if (ParseDurationUs(tn->Attr("interval"), us)) t.intervalUs = static_cast<int>(us);
                else result.warnings.push_back("任务 '" + t.name + "' 的 interval '" +
                                               tn->Attr("interval") + "' 解析不了，按 0（跟随工程周期）");
            }
            try {
                t.priority = std::stoi(tn->Attr("priority", "0"));
            } catch (const std::exception&) {
                result.warnings.push_back("任务 '" + t.name + "' 的 priority '" +
                                          tn->Attr("priority") + "' 解析不了，按 0");
            }
            for (const Node* pi : tn->Children("pouInstance")) {
                const std::string pou = pi->Attr("typeName", pi->Attr("name"));
                if (!pou.empty()) t.pous.push_back(pou);
            }
            doc.tasks.push_back(std::move(t));
        }
    }
    if (!doc.ethercat.cycleUs) doc.ethercat.cycleUs = 1000;   // 导入工程给个能跑的默认周期
    return true;
}

bool ImportPlcOpenXmlFile(const std::string& path, ProjectDoc& doc,
                          PlcOpenResult& result, std::string& err) {
    std::string text;
    if (!ReadFileText(path, text, err)) return false;
    return ImportPlcOpenXml(text, doc, result, err);
}

}  // namespace ladderapp
