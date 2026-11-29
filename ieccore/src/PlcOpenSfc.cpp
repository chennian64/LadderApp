// IEC 61131-10 / PLCopen TC6 XML v2.01 —— SFC 导入导出的实现。
// 结构与命名空间严格按 docs/refs/tc6_xml_v201.xsd（schemas 里的 sfcObjects /
// actionBlock / transition / *Divergence / *Convergence / jumpStep / macroStep）。
#include "ladderapp/iec/PlcOpenSfc.hpp"
#include "ladderapp/iec/SfcFlags.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <map>
#include <set>
#include <vector>

#include <nlohmann/json.hpp>

namespace ladderapp {
namespace {

using xml::Node;
using xml::Writer;
using nlohmann::json;

// ---- 小工具 ----
std::string Num(double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.0f", v);
    return b;
}
std::string LNum(long long v) { return std::to_string(v); }

std::string ToLowerAscii(const std::string& s) {
    std::string r = s;
    for (char& ch : r)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return r;
}

void WritePos(Writer& w, double x, double y, const char* tag) {
    w.Leaf(tag, {{"x", Num(x)}, {"y", Num(y)}});
}
// ppx:formattedText：恰一个 xhtml 命名空间的子元素，文本走 CDATA（ST/IL 源码里
// <、& 常见，转义反而难读）。用 <xhtml:p> 而不是裸 <xhtml> —— 后者落在
// <project> 的默认命名空间里，schema 的 formattedText 不收。
void WriteFormatted(Writer& w, const char* tag, const std::string& text) {
    w.Open(tag);
    w.Open("xhtml:p", {{"xmlns:xhtml", "http://www.w3.org/1999/xhtml"}});
    w.Cdata(text);
    w.Close();
    w.Close();
}
// formattedText 正文：新写 <xhtml:p>，老档/第三方可能写裸 <xhtml>，两者都收。
std::string ReadFmtBody(const Node& b) {
    const Node* x = b.Child("xhtml:p");
    if (x == nullptr) x = b.Child("xhtml");
    return x != nullptr ? x->text : b.text;
}
// 厂商扩展点：<addData><data name="ladderapp-sfc-ext" handleUnknown="discard">
// CDATA(json)</data></addData>。schema 的 addData 就是给厂商扩展用的；不认识的
// 读者（handleUnknown="discard"）会整块忽略，标准语义不退化。
void WriteExt(Writer& w, const json& ext) {
    if (ext.empty()) return;
    w.Open("addData");
    w.Open("data", {{"name", "ladderapp-sfc-ext"}, {"handleUnknown", "discard"}});
    w.Cdata(ext.dump());
    w.Close();
    w.Close();
}
bool ReadExt(const Node& el, json& out) {
    const Node* ad = el.Child("addData");
    if (ad == nullptr) return false;
    for (const Node* d : ad->Children("data")) {
        if (d->Attr("name") == "ladderapp-sfc-ext") {
            try {
                out = json::parse(d->text);
                return true;
            } catch (const json::exception&) {
                return false;
            }
        }
    }
    return false;
}
std::string JStr(const json& j, const char* k) {
    if (!j.is_object()) return {};
    const auto it = j.find(k);
    return (it != j.end() && it->is_string()) ? it->get<std::string>() : std::string();
}
bool JBool(const json& j, const char* k) {
    if (!j.is_object()) return false;
    const auto it = j.find(k);
    return it != j.end() && it->is_boolean() && it->get<bool>();
}

// 元素类别（导入侧按 localId 反查用）
enum class Kind { Step, Macro, Transition, SelDiv, SelConv, SimDiv, SimConv, Jump, ActionBlock };

// 条件体/动作体语言标签：ST（默认）或 IL —— 与 SfcSupportedActionLanguages 同一口径
const char* LangTag(const std::string& lang) {
    return (lang == "IL" || lang == "il") ? "IL" : "ST";
}

// ===========================================================================
// 导出
// ===========================================================================

void WriteStepExt(Writer& w, const SfcStep& s, bool macro) {
    json e = json::object();
    if (s.final) e["final"] = true;
    if (!s.timeout.empty()) e["timeout"] = s.timeout;
    if (!s.timeoutFlag.empty()) e["timeoutFlag"] = s.timeoutFlag;
    if (!s.minTime.empty()) e["minTime"] = s.minTime;
    if (!s.entryAction.empty()) e["entryAction"] = s.entryAction;
    if (!s.exitAction.empty()) e["exitAction"] = s.exitAction;
    if (!s.comment.empty()) e["comment"] = s.comment;
    if (s.breakpoint) e["breakpoint"] = true;
    if (s.breakpointOff) e["breakpointOff"] = true;
    // macroStep 没有 initialStep 属性：宏步的 initial 只能走扩展
    if (macro && s.initial) e["initial"] = true;
    WriteExt(w, e);
}

void WriteTransExt(Writer& w, const SfcTransition& t) {
    json e = json::object();
    if (!t.comment.empty()) e["comment"] = t.comment;
    if (t.breakpoint) e["breakpoint"] = true;
    if (t.breakpointOff) e["breakpointOff"] = true;
    WriteExt(w, e);
}

// 动作挂接的扩展：互锁 / 指示器（PLCopen 的 <action> 只有 qualifier/duration/
// indicator 三个标准属性；互锁无标准表示，指示器标准是单字符串而我们是表）。
json AssocExt(const SfcActionAssoc& a) {
    json e = json::object();
    if (!a.interlock.empty()) e["interlock"] = a.interlock;
    if (!a.indicators.empty()) e["indicators"] = a.indicators;
    return e;
}

// 写一个动作挂接的 <action>（引用或内联）
void WriteActionAssoc(Writer& w, const SfcActionAssoc& a, long long localId,
                      double relY, PlcOpenResult& res) {
    std::vector<std::pair<std::string, std::string>> attrs{
        {"localId", LNum(localId)}, {"qualifier", a.qualifier.empty() ? "N" : a.qualifier}};
    if (!a.time.empty()) attrs.push_back({"duration", a.time});
    if (!a.indicators.empty()) {
        std::string ind;
        for (const auto& s : a.indicators) {
            if (!ind.empty()) ind += ",";
            ind += s;
        }
        attrs.push_back({"indicator", ind});
    }
    w.Open("action", attrs);
    WritePos(w, 0, relY, "relPosition");
    if (!a.body.empty()) {
        w.Open("inline");
        WriteFormatted(w, LangTag(a.language), a.body);
        w.Close();
    } else if (!a.action.empty()) {
        w.Leaf("reference", {{"name", a.action}});
    } else {
        res.warnings.push_back("SFC 动作挂接既无引用名也无内联体，已跳过");
    }
    WriteExt(w, AssocExt(a));
    w.Close();
}

void WriteSfcBodyImpl(Writer& w, const SfcChart& c, PlcOpenResult& res) {
    w.Open("SFC");

    std::map<std::string, const SfcStep*> stepById;
    for (const auto& s : c.steps) stepById[s.id] = &s;

    // 数字 localId 分配（schema 的 localId 是 xsd:unsignedLong，我们的 id 是
    // "s0"/"t0" 这类字符串，必须映射）。合成元素排在后面。
    std::map<std::string, long long> sid, tid;
    long long next = 1;
    for (const auto& s : c.steps) sid[s.id] = next++;
    for (const auto& t : c.transitions) tid[t.id] = next++;

    // 简单出/入边（from/to 恰为单元素）。多源/多目标是并行汇合/分叉，另走合成元素。
    // 跳转令牌不进 simpleIn：它的下游是 jumpStep（goal by targetName），目标步的
    // 入线不能再被它占一份，否则导入侧会把同一目标解出两次。
    std::map<std::string, std::vector<const SfcTransition*>> simpleOut, simpleIn;
    std::map<std::string, std::vector<const SfcTransition*>> convOut;  // step -> 参与并行汇合的转换
    std::map<std::string, std::vector<long long>> divIn;   // 并行分叉的目标步 -> simultaneousDivergence(s)
    for (const auto& t : c.transitions) {
        if (t.from.size() == 1) simpleOut[t.from[0]].push_back(&t);
        else for (const auto& s : t.from) convOut[s].push_back(&t);
        if (t.to.size() == 1 && !t.jump) simpleIn[t.to[0]].push_back(&t);
    }

    // 合成元素 localId
    std::map<std::string, long long> sdId, scId, sdivId, sconvId, jsId, abId;
    for (const auto& s : c.steps) {
        // 用 find 而不是 operator[]：后者会为"没有入/出边的步"插一个空 vector 进去，
        // 后面按 size()/front() 读就是"有条数 0 的边"，front() 直接是 UB。
        const auto so = simpleOut.find(s.id);
        if (so != simpleOut.end() && so->second.size() > 1) sdId[s.id] = next++;
        const auto si = simpleIn.find(s.id);
        if (si != simpleIn.end() && si->second.size() > 1) scId[s.id] = next++;
    }
    for (const auto& t : c.transitions) {
        if (t.to.size() > 1) sdivId[t.id] = next++;
        if (t.from.size() > 1) sconvId[t.id] = next++;
        if (t.jump) jsId[t.id] = next++;
        if (!t.jump && t.to.empty())
            res.warnings.push_back("SFC 转换 '" + t.id + "' 没有目标步，已跳过导出");
    }
    // 并行分叉的目标步 -> simultaneousDivergence localId。多目标转换不产 simpleIn，
    // 这些目标步写的 connectionPointIn 必须指到 simultaneousDivergence，否则入点为空。
    for (const auto& t : c.transitions)
        if (t.to.size() > 1 && sdivId.count(t.id))
            for (const auto& s : t.to) divIn[s].push_back(sdivId[t.id]);
    long long abNext = next;
    for (const auto& s : c.steps)
        if (!s.actions.empty()) abId[s.id] = abNext++;

    // 一个 step 的 out 若同时被"选择分支"和"并行汇合"用到，则一个
    // connectionPointOut 表达不了（schema：step 的 connectionPointOut maxOccurs=1）
    for (const auto& s : c.steps) {
        const auto so = simpleOut.find(s.id);
        const auto co = convOut.find(s.id);
        if (so != simpleOut.end() && so->second.size() > 1 && co != convOut.end() &&
            !co->second.empty())
            res.warnings.push_back("SFC 步 '" + s.name +
                                   "' 的出口同时用于选择分支与并行汇合，PLCopen 无法"
                                   "单点表达，已按选择分支导出");
    }

    // 一条转换的输入源元素 localId
    auto inSrcOf = [&](const SfcTransition& t) -> long long {
        if (t.from.size() == 1) {
            const std::string& s = t.from[0];
            const auto so = simpleOut.find(s);
            if (so != simpleOut.end() && so->second.size() > 1 && sdId.count(s))
                return sdId[s];
            const auto it = sid.find(s);
            return it != sid.end() ? it->second : -1;
        }
        const auto it = sconvId.find(t.id);
        return it != sconvId.end() ? it->second : -1;
    };
    // 一条转换的输出目标元素 localId
    auto outDstOf = [&](const SfcTransition& t) -> long long {
        if (t.jump) {
            const auto it = jsId.find(t.id);
            return it != jsId.end() ? it->second : -1;
        }
        if (t.to.size() == 1) {
            const std::string& s = t.to[0];
            const auto si = simpleIn.find(s);
            if (si != simpleIn.end() && si->second.size() > 1 && scId.count(s))
                return scId[s];
            const auto it = sid.find(s);
            return it != sid.end() ? it->second : -1;
        }
        const auto it = sdivId.find(t.id);
        return it != sdivId.end() ? it->second : -1;
    };

    // 一个 step 的直接上游生产者（本图元 connectionPointIn 要引用的那个 localId）。
    // schema 的 connectionPointOut **不接受 <connection>** —— 引用只能写在 consumer
    // 侧的 connectionPointIn 里。所以"谁连进这个步"必须由步自己声明，否则除跳转
    // （jumpStep 有入点）以外所有转换的目标都解不出来。
    std::vector<long long> ups;
    auto upstreamOf = [&](const std::string& step,
                          std::vector<long long>& out) -> void {
        out.clear();
        auto pushUnique = [&](long long id) {
            if (std::find(out.begin(), out.end(), id) == out.end()) out.push_back(id);
        };
        // 并行分叉的目标步：合入全部 simultaneousDivergence（不早退，避免丢弃同一步的其他选择/常规入边）
        const auto dv = divIn.find(step);
        if (dv != divIn.end()) {
            for (long long did : dv->second) pushUnique(did);
        }
        const auto si = simpleIn.find(step);
        if (si == simpleIn.end() || si->second.empty()) return;
        if (si->second.size() > 1) {
            // 选择汇合：多条转换汇入。导出侧恒建 selectionConvergence，上游是它。
            const auto sc = scId.find(step);
            if (sc != scId.end()) { pushUnique(sc->second); return; }
            for (const SfcTransition* t : si->second) pushUnique(tid[t->id]);
            return;
        }
        // 单入边。并行汇合（这条转换本身多源）的上游是 simultaneousConvergence，
        // 但**本步的入线仍指向那条转换**（链是 源步 -> simConv -> 转换 -> 本步），
        // 指到 simConv 会让导入侧反推出的转换没有下游。
        pushUnique(tid[si->second.front()->id]);
    };

    // ---- 步 / 宏步 ----
    for (const auto& s : c.steps) {
        const bool macro = !s.subchart.steps.empty();
        std::vector<std::pair<std::string, std::string>> attrs{
            {"localId", LNum(sid[s.id])}, {"name", s.name}};
        if (!macro && s.initial) attrs.push_back({"initialStep", "true"});
        w.Open(macro ? "macroStep" : "step", attrs);
        WritePos(w, s.x, s.y, "position");
        // 入点：本步的直接上游生产者（转换 / 选择汇合 / 并行汇合）。
        // schema 的 step 序列是 position, connectionPointIn, connectionPointOut,
        // connectionPointOutAction, ... —— 入点必须在出点之前。
        ups.clear();
        upstreamOf(s.id, ups);
        for (long long u : ups) {
            w.Open("connectionPointIn");
            w.Leaf("connection", {{"refLocalId", LNum(u)}});
            w.Close();
        }
        w.Leaf("connectionPointOut");   // 出点恒写：可能被选择分支/并行汇合引用
        if (abId.count(s.id)) w.Leaf("connectionPointOutAction");
        if (macro) {
            w.Open("body");
            WriteSfcBodyImpl(w, s.subchart, res);
            w.Close();
        }
        WriteStepExt(w, s, macro);
        w.Close();
    }

    // ---- 选择分支（一个 step 出多条转换）----
    for (const auto& s : c.steps) {
        const auto it = sdId.find(s.id);
        if (it == sdId.end()) continue;
        const auto so = simpleOut.find(s.id);
        if (so == simpleOut.end() || so->second.empty()) continue;   // 见上文注释
        w.Open("selectionDivergence", {{"localId", LNum(it->second)}});
        WritePos(w, s.x + 10, s.y + 30, "position");
        w.Open("connectionPointIn");
        w.Leaf("connection", {{"refLocalId", LNum(sid[s.id])}});
        w.Close();
        int k = 0;
        for (const auto* t : so->second) {
            w.Open("connectionPointOut", {{"formalParameter", LNum(k++)}});
            w.Close();
        }
        w.Close();
    }

    // ---- 选择汇合（多条转换汇到一个 step）----
    for (const auto& s : c.steps) {
        const auto it = scId.find(s.id);
        if (it == scId.end()) continue;
        const auto si = simpleIn.find(s.id);
        if (si == simpleIn.end() || si->second.empty()) continue;   // 见上文注释
        const std::vector<const SfcTransition*>& ins = si->second;
        double y = s.y;
        for (const auto* t : ins)
            if (stepById.count(t->from.empty() ? std::string() : t->from[0]))
                y = std::min(y, stepById[t->from[0]]->y);
        w.Open("selectionConvergence", {{"localId", LNum(it->second)}});
        WritePos(w, s.x - 10, y, "position");
        for (const auto* t : ins) {
            w.Open("connectionPointIn");
            w.Leaf("connection", {{"refLocalId", LNum(tid[t->id])}});
            w.Close();
        }
        w.Leaf("connectionPointOut");
        w.Close();
    }

    // ---- 并行分叉（一条转换出多个目标步）----
    for (const auto& t : c.transitions) {
        const auto it = sdivId.find(t.id);
        if (it == sdivId.end()) continue;
        const SfcStep* src = nullptr;
        if (!t.from.empty() && stepById.count(t.from[0])) src = stepById[t.from[0]];
        const double bx = src != nullptr ? src->x : 0;
        const double by = src != nullptr ? src->y + 30 : 0;
        w.Open("simultaneousDivergence", {{"localId", LNum(it->second)}});
        WritePos(w, bx + 10, by, "position");
        w.Open("connectionPointIn");
        w.Leaf("connection", {{"refLocalId", LNum(tid[t.id])}});
        w.Close();
        int k = 0;
        for (std::size_t i = 0; i < t.to.size(); ++i) {
            w.Open("connectionPointOut", {{"formalParameter", LNum(k++)}});
            w.Close();
        }
        w.Close();
    }

    // ---- 并行汇合（多个源步汇到一条转换）----
    for (const auto& t : c.transitions) {
        const auto it = sconvId.find(t.id);
        if (it == sconvId.end()) continue;
        double y = 0;
        for (const auto& s : t.from)
            if (stepById.count(s)) y = std::max(y, stepById[s]->y + 30);
        w.Open("simultaneousConvergence", {{"localId", LNum(it->second)}});
        WritePos(w, 0, y, "position");
        for (const auto& s : t.from) {
            w.Open("connectionPointIn");
            w.Leaf("connection", {{"refLocalId", LNum(sid[s])}});
            w.Close();
        }
        w.Leaf("connectionPointOut");
        w.Close();
    }

    // ---- 转换 ----
    for (const auto& t : c.transitions) {
        if (t.to.empty() && !t.jump) continue;
        std::vector<std::pair<std::string, std::string>> attrs{{"localId", LNum(tid[t.id])}};
        if (t.priority != 0) attrs.push_back({"priority", LNum(t.priority)});
        w.Open("transition", attrs);
        const long long inId = inSrcOf(t);
        const long long dstId = outDstOf(t);
        // 位置：取源步与目标步的中点（我们模型不给转换存坐标）
        double px = 0, py = 0;
        if (!t.from.empty() && stepById.count(t.from[0])) {
            px = stepById[t.from[0]]->x;
            py = stepById[t.from[0]]->y + 20;
        }
        WritePos(w, px, py, "position");
        if (inId > 0) {
            w.Open("connectionPointIn");
            w.Leaf("connection", {{"refLocalId", LNum(inId)}});
            w.Close();
        }
        if (dstId > 0) w.Leaf("connectionPointOut");
        w.Open("condition");
        w.Open("inline");
        WriteFormatted(w, LangTag(t.language), t.condition);
        w.Close();
        w.Close();
        WriteTransExt(w, t);
        w.Close();

        // 跳转：转换之后接一个 <jumpStep targetName=目标步名>
        if (t.jump) {
            const auto it = jsId.find(t.id);
            const std::string tgt = t.to.empty() ? std::string() : t.to[0];
            std::string tgtName = tgt;
            if (stepById.count(tgt)) tgtName = stepById[tgt]->name;
            w.Open("jumpStep", {{"localId", LNum(it->second)}, {"targetName", tgtName}});
            WritePos(w, px + 10, py + 20, "position");
            w.Open("connectionPointIn");
            w.Leaf("connection", {{"refLocalId", LNum(tid[t.id])}});
            w.Close();
            w.Close();
        }
    }

    // ---- 动作块 ----
    long long actionSeq = abNext;   // abId 分配后 abNext 已是"下一个空号"
    for (const auto& s : c.steps) {
        const auto it = abId.find(s.id);
        if (it == abId.end()) continue;
        w.Open("actionBlock", {{"localId", LNum(it->second)}});
        WritePos(w, s.x + 20, s.y, "position");
        w.Open("connectionPointIn");
        w.Leaf("connection", {{"refLocalId", LNum(sid[s.id])}});
        w.Close();
        double relY = 0;
        for (const auto& a : s.actions) {
            WriteActionAssoc(w, a, actionSeq++, relY, res);
            relY += 20;
        }
        w.Close();
    }

    // ---- 图级扩展（flags / calcActiveTransOnly）----
    {
        json ce = json::object();
        if (!c.flags.empty()) {
            json fl = json::object();
            for (const auto& kv : c.flags)
                fl[kv.first] = {{"use", kv.second.use}, {"declare", kv.second.declare}};
            ce["flags"] = std::move(fl);
        }
        if (c.calcActiveTransOnly) ce["calcActiveTransOnly"] = true;
        WriteExt(w, ce);
    }

    w.Close();   // SFC
}

}  // namespace

void WriteSfcActions(Writer& w, const SfcChart& c, PlcOpenResult& res) {
    (void)res;
    if (c.actions.empty()) return;
    w.Open("actions");
    for (const auto& a : c.actions) {
        w.Open("action", {{"name", a.name}});
        w.Open("body");
        WriteFormatted(w, LangTag(a.language), a.body);
        w.Close();
        w.Close();
    }
    w.Close();
}

void WriteSfcBody(Writer& w, const SfcChart& c, PlcOpenResult& res) {
    WriteSfcBodyImpl(w, c, res);
}

// ===========================================================================
// 导入
// ===========================================================================
namespace {

struct Elem {
    Kind kind = Kind::Step;
    std::string localId;
    const Node* node = nullptr;
    std::vector<std::string> inRefs;   // connectionPointIn 里的 refLocalId（按序）
    // 步/转换的语义字段
    std::string name;                  // step/macro 的 name
    std::string targetName;            // jumpStep 的 targetName
};

Kind KindOf(const std::string& tag) {
    const std::string t = tag;
    if (t == "step") return Kind::Step;
    if (t == "macroStep") return Kind::Macro;
    if (t == "transition") return Kind::Transition;
    if (t == "selectionDivergence") return Kind::SelDiv;
    if (t == "selectionConvergence") return Kind::SelConv;
    if (t == "simultaneousDivergence") return Kind::SimDiv;
    if (t == "simultaneousConvergence") return Kind::SimConv;
    if (t == "jumpStep") return Kind::Jump;
    return Kind::ActionBlock;
}

bool IsSfcTag(const std::string& tag) {
    static const std::set<std::string> kTags = {
        "step", "macroStep", "transition", "selectionDivergence",
        "selectionConvergence", "simultaneousDivergence", "simultaneousConvergence",
        "jumpStep", "actionBlock"};
    return kTags.count(tag) != 0;
}

double PosX(const Node& el, double dflt) {
    const Node* p = el.Child("position");
    if (p == nullptr) return dflt;
    try { return std::stod(p->Attr("x")); } catch (const std::exception&) { return dflt; }
}
double PosY(const Node& el, double dflt) {
    const Node* p = el.Child("position");
    if (p == nullptr) return dflt;
    try { return std::stod(p->Attr("y")); } catch (const std::exception&) { return dflt; }
}
void CollectInRefs(const Node& el, Elem& e) {
    for (const Node* cp : el.Children("connectionPointIn"))
        for (const Node* c : cp->Children("connection"))
            e.inRefs.push_back(c->Attr("refLocalId"));
}
// 条件体：<condition><inline><ST|IL>..</ST|IL></inline></condition>，或
// <condition><reference name="T1"/></condition>（命名转移，本项目无此概念 -> 警告）
void ReadCondition(const Node& tr, std::string& cond, std::string& lang, PlcOpenResult& res) {
    const Node* c = tr.Child("condition");
    if (c == nullptr) return;
    if (const Node* in = c->Child("inline")) {
        if (!in->children.empty()) {
            const Node& b = in->children.front();
            lang = (b.name == "IL" || b.name == "il") ? "IL" : "ST";
            cond = ReadFmtBody(b);
        }
        return;
    }
    if (const Node* r = c->Child("reference")) {
        res.warnings.push_back("SFC 转换引用了命名转移 '" + r->Attr("name") +
                               "'（本项目转换条件为内联），条件按空处理");
    }
}

void ReadActionsInto(const Node& el, std::vector<SfcActionAssoc>& out, PlcOpenResult& res) {
    for (const Node* a : el.Children("action")) {
        SfcActionAssoc assoc;
        assoc.qualifier = a->Attr("qualifier", "N");
        // 限定符导入侧就要校验，不能等编译期。外来文件给个不认识的值，照单收下
        // 的后果是：图上看不出异常，一路带到 SfcCompiler 才报错，而那时用户早
        // 就忘了这个文件是导进来的。处理口径与 FBD 的引脚修饰一致——点名 + 降级
        // 成 N，绝不让非法值渗进模型（本工具自己写的工程永远是合法值）。
        if (!SfcIsValidQualifier(assoc.qualifier)) {
            res.warnings.push_back("SFC 动作的限定符 \"" + assoc.qualifier +
                                   "\" 不是 IEC 61131-3 的动作限定符，已按 N 导入");
            assoc.qualifier = "N";
        }
        assoc.time = a->Attr("duration");
        const std::string ind = a->Attr("indicator");
        if (!ind.empty()) {
            std::size_t p = 0;
            while (p <= ind.size()) {
                const std::size_t comma = ind.find(',', p);
                const std::size_t end = comma == std::string::npos ? ind.size() : comma;
                const std::string one = ind.substr(p, end - p);
                if (!one.empty()) assoc.indicators.push_back(one);
                if (comma == std::string::npos) break;
                p = comma + 1;
            }
        }
        if (const Node* r = a->Child("reference")) {
            assoc.action = r->Attr("name");
        } else if (const Node* in = a->Child("inline")) {
            if (!in->children.empty()) {
                const Node& b = in->children.front();
                assoc.language = (b.name == "IL" || b.name == "il") ? "IL" : "ST";
                assoc.body = ReadFmtBody(b);
            }
        } else {
            res.warnings.push_back("SFC 动作挂接既无引用也无内联体，已跳过");
            continue;
        }
        json ext;
        if (ReadExt(*a, ext)) {
            assoc.interlock = JStr(ext, "interlock");
            if (ext.is_object() && ext.contains("indicators") && ext["indicators"].is_array()) {
                std::vector<std::string> inds;
                for (const auto& item : ext["indicators"]) {
                    if (item.is_string()) {
                        std::string s = item.get<std::string>();
                        if (!s.empty()) inds.push_back(std::move(s));
                    }
                }
                assoc.indicators = std::move(inds);
            }
        }
        out.push_back(std::move(assoc));
    }
}

// 收集本层全部 SFC 图元（不含嵌套 macroStep 的 body —— 那是子图，单独递归）
void CollectElems(const Node& sfc, std::vector<Elem>& out, PlcOpenResult& res) {
    for (const Node& ch : sfc.children) {
        if (!IsSfcTag(ch.name)) continue;
        Elem e;
        e.kind = KindOf(ch.name);
        e.localId = ch.Attr("localId");
        e.node = &ch;
        if (ch.name == "step" || ch.name == "macroStep") e.name = ch.Attr("name");
        if (ch.name == "jumpStep") e.targetName = ch.Attr("targetName");
        CollectInRefs(ch, e);
        if (e.localId.empty()) {
            res.warnings.push_back("SFC 图元 <" + ch.name + "> 缺 localId，已跳过");
            continue;
        }
        out.push_back(std::move(e));
    }
}

}  // namespace

bool ReadSfcBody(const Node& sfc, SfcChart& c, PlcOpenResult& res) {
    // ---- 图级扩展（flags / calcActiveTransOnly）----
    {
        json ce;
        if (ReadExt(sfc, ce) && ce.is_object()) {
            c.calcActiveTransOnly = JBool(ce, "calcActiveTransOnly");
            if (ce.contains("flags") && ce["flags"].is_object()) {
                for (auto it = ce["flags"].begin(); it != ce["flags"].end(); ++it) {
                    bool known = false;
                    for (int fi = 0; fi < kSfcFlagCount; ++fi) {
                        const char* fn = SfcFlagName(static_cast<SfcFlag>(fi));
                        if (std::string(fn) == "MAX") continue;
                        if (it.key() == fn) { known = true; break; }
                    }
                    if (!known || !it.value().is_object()) continue;
                    SfcChart::FlagOption opt;
                    if (it.value().contains("use") && it.value()["use"].is_boolean())
                        opt.use = it.value()["use"].get<bool>();
                    if (it.value().contains("declare") && it.value()["declare"].is_boolean())
                        opt.declare = it.value()["declare"].get<bool>();
                    c.flags[it.key()] = opt;
                }
            }
        }
    }

    std::vector<Elem> elems;
    CollectElems(sfc, elems, res);

    std::map<std::string, const Elem*> byId;
    for (const auto& e : elems) byId[e.localId] = &e;

    // 反向：源 localId -> 引用它的元素（按序）
    std::map<std::string, std::vector<const Elem*>> consumers;
    for (const auto& e : elems)
        for (const auto& r : e.inRefs) consumers[r].push_back(&e);

    // ---- 步 / 宏步 ----
    std::map<std::string, std::string> stepIdByLocal;   // localId -> 新 step id
    int stepN = 0;
    for (const auto& e : elems) {
        if (e.kind != Kind::Step && e.kind != Kind::Macro) continue;
        SfcStep s;
        s.id = "s" + std::to_string(stepN++);
        s.name = e.name.empty() ? s.id : e.name;
        s.initial = (e.node->Attr("initialStep") == "true");
        s.x = PosX(*e.node, 0);
        s.y = PosY(*e.node, 0);
        json ext;
        if (ReadExt(*e.node, ext)) {
            s.final = JBool(ext, "final");
            s.timeout = JStr(ext, "timeout");
            s.timeoutFlag = JStr(ext, "timeoutFlag");
            s.minTime = JStr(ext, "minTime");
            s.entryAction = JStr(ext, "entryAction");
            s.exitAction = JStr(ext, "exitAction");
            s.comment = JStr(ext, "comment");
            s.breakpoint = JBool(ext, "breakpoint");
            s.breakpointOff = JBool(ext, "breakpointOff");
            if (e.kind == Kind::Macro && JBool(ext, "initial")) s.initial = true;
        }
        if (e.kind == Kind::Macro) {
            const Node* body = e.node->Child("body");
            if (body != nullptr && !body->children.empty()) {
                const Node& sub = body->children.front();
                if (sub.name == "SFC") ReadSfcBody(sub, s.subchart, res);
            }
        }
        stepIdByLocal[e.localId] = s.id;
        c.steps.push_back(std::move(s));
    }
    // 步名 -> 新 id（jumpStep@targetName 按名引用，大小写不敏感）
    std::map<std::string, std::string> stepIdByName;
    for (const auto& s : c.steps) stepIdByName[ToLowerAscii(s.name)] = s.id;

    // ---- 解出"上游步集合"（给一条转换的输入）----
    auto stepsUpstreamOf = [&](const std::string& srcLocalId,
                               std::vector<std::string>& from, PlcOpenResult& r) -> bool {
        const auto it = byId.find(srcLocalId);
        if (it == byId.end()) return false;
        const Elem* src = it->second;
        switch (src->kind) {
        case Kind::Step:
        case Kind::Macro:
            from.push_back(stepIdByLocal[src->localId]);
            return true;
        case Kind::SelDiv: {
            // 选择分支的入点是那个 step
            if (!src->inRefs.empty()) {
                const auto s = stepIdByLocal.find(src->inRefs[0]);
                if (s != stepIdByLocal.end()) { from.push_back(s->second); return true; }
            }
            return false;
        }
        case Kind::SimConv:
            for (const auto& rr : src->inRefs) {
                const auto s = stepIdByLocal.find(rr);
                if (s != stepIdByLocal.end()) from.push_back(s->second);
            }
            return !from.empty();
        default:
            r.warnings.push_back("SFC 转换的上游是未预期的图元，已按无源处理");
            return false;
        }
    };
    // 解出"下游步集合"（一条转换的输出）
    auto stepsDownstreamOf = [&](const Elem& tr, std::vector<std::string>& to,
                                 bool& jump, PlcOpenResult& r) -> bool {
        const auto it = consumers.find(tr.localId);
        if (it == consumers.end()) return false;
        for (const Elem* cons : it->second) {
            switch (cons->kind) {
            case Kind::Step:
            case Kind::Macro:
                to.push_back(stepIdByLocal[cons->localId]);
                break;
            case Kind::SelConv: {
                // 选择汇合的出点接到那个 step
                const auto c2 = consumers.find(cons->localId);
                if (c2 != consumers.end())
                    for (const Elem* cc : c2->second)
                        if (cc->kind == Kind::Step || cc->kind == Kind::Macro)
                            to.push_back(stepIdByLocal[cc->localId]);
                break;
            }
            case Kind::SimDiv: {
                const auto c2 = consumers.find(cons->localId);
                if (c2 != consumers.end())
                    for (const Elem* cc : c2->second)
                        if (cc->kind == Kind::Step || cc->kind == Kind::Macro)
                            to.push_back(stepIdByLocal[cc->localId]);
                break;
            }
            case Kind::Jump: {
                jump = true;
                const auto s = stepIdByName.find(ToLowerAscii(cons->targetName));
                if (s != stepIdByName.end()) to.push_back(s->second);
                else r.warnings.push_back("SFC 跳转目标步 '" + cons->targetName +
                                          "' 不存在，跳转目标按空处理");
                break;
            }
            case Kind::SelDiv: {
                // 转换的下游挂着选择分支元素：规范的选择分支是"分支转换分别接
                // 编号出点"，而不是转换直接喂一个 divergence。这种结构本模型
                // 表达不了，点名 + 丢弃该转换的目标（绝不能静默变成空目标）。
                r.warnings.push_back(
                    "SFC 转换的下游是 <selectionDivergence>：选择分支的各支路"
                    "必须由分支转换承载，该转换的目标步按空处理");
                break;
            }
            default:
                break;
            }
        }
        return !to.empty();
    };

    // ---- 转换 ----
    int transN = 0;
    for (const auto& e : elems) {
        if (e.kind != Kind::Transition) continue;
        SfcTransition t;
        t.id = "t" + std::to_string(transN++);
        for (const auto& ref : e.inRefs) {
            std::vector<std::string> oneFrom;
            stepsUpstreamOf(ref, oneFrom, res);
            for (auto& sidRef : oneFrom) {
                if (std::find(t.from.begin(), t.from.end(), sidRef) == t.from.end())
                    t.from.push_back(std::move(sidRef));
            }
        }
        bool jump = false;
        stepsDownstreamOf(e, t.to, jump, res);
        t.jump = jump;
        ReadCondition(*e.node, t.condition, t.language, res);
        if (t.jump && t.condition.empty()) t.condition = "TRUE";
        try {
            t.priority = std::stoi(e.node->Attr("priority", "0"));
        } catch (const std::exception&) {
            res.warnings.push_back("SFC 转换的 priority '" + e.node->Attr("priority") +
                                   "' 解析不了，按 0");
        }
        json ext;
        if (ReadExt(*e.node, ext)) {
            t.comment = JStr(ext, "comment");
            t.breakpoint = JBool(ext, "breakpoint");
            t.breakpointOff = JBool(ext, "breakpointOff");
        }
        // 源或目标任一侧解不出来，整条转换必须丢掉：本模型的 JSON
        // （SfcToJson/SfcFromJson）不接受空 from/to，硬留一条"半条转换"
        // 会让后续载入整个工程失败。点名说清是哪条、哪一侧没了。
        if (t.from.empty() || t.to.empty()) {
            const char* side = t.from.empty()
                                   ? (t.to.empty() ? "源和目标" : "源")
                                   : "目标";
            res.warnings.push_back("SFC 转换 '" + t.id + "' 的" + side +
                                   "步解不出来（连接指向的图元缺失或类型不对），该转换已跳过");
            continue;
        }
        c.transitions.push_back(std::move(t));
    }

    // ---- 动作块：挂到 connectionPointIn 指向的步上 ----
    for (const auto& e : elems) {
        if (e.kind != Kind::ActionBlock) continue;
        if (e.inRefs.empty()) {
            res.warnings.push_back("SFC 动作块没有连到任何步，已跳过");
            continue;
        }
        const auto it = stepIdByLocal.find(e.inRefs[0]);
        if (it == stepIdByLocal.end()) {
            res.warnings.push_back("SFC 动作块连到非步图元，已跳过");
            continue;
        }
        SfcStep* target = nullptr;
        for (auto& s : c.steps)
            if (s.id == it->second) target = &s;
        if (target == nullptr) continue;
        ReadActionsInto(*e.node, target->actions, res);
    }

    return true;
}

void ReadSfcActions(const Node& actions, SfcChart& c, PlcOpenResult& res) {
    for (const Node* a : actions.Children("action")) {
        SfcAction act;
        act.name = a->Attr("name");
        if (act.name.empty()) {
            res.warnings.push_back("SFC 命名动作缺 name，已跳过");
            continue;
        }
        if (const Node* body = a->Child("body")) {
            if (!body->children.empty()) {
                const Node& b = body->children.front();
                act.language = (b.name == "IL" || b.name == "il") ? "IL" : "ST";
                act.body = ReadFmtBody(b);
            }
        }
        c.actions.push_back(std::move(act));
    }
}

}  // namespace ladderapp
