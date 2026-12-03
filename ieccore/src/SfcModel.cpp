// ieccore：SFC 数据模型实现 —— JSON 序列化。
#include "ladderapp/iec/SfcModel.hpp"

#include "ladderapp/iec/SfcFlags.hpp"   // flags 键名校验（15 项 FlagDefinition 名单）

#include <cctype>

namespace ladderapp {

namespace {
// 限定符清单的唯一来源；头文件里的 SfcSupportedQualifiers() 把它同时交给编辑器、
// 序列化和编译器，避免各处各自硬编码而互相漂移。
// 顺序 = IEC 61131-3 表里的顺序（非定时族在前、定时族在后），编辑器下拉照此展示。
const std::vector<std::string> kQualifiers = {"N", "S", "R", "P",  "P1", "P0",
                                              "L", "D", "SD", "DS", "SL"};
// 定时族：动作时间必填（IEC 的 action_time，只有这五个限定符带）
const std::vector<std::string> kTimedQualifiers = {"L", "D", "SD", "DS", "SL"};
// 动作体语言名单（与限定符表同一处定义的理由：以前限定符在四处各自硬编码，
// 加一个就把某处漏掉而静默丢数据。语言现在只两个值，但同一个坑不分大小）
const std::vector<std::string> kActionLangs = {"ST", "IL"};

bool IsDefaultStLang(const std::string& lang) {
    return lang.empty() ||
           (lang.size() == 2 &&
            std::toupper(static_cast<unsigned char>(lang[0])) == 'S' &&
            std::toupper(static_cast<unsigned char>(lang[1])) == 'T');
}
} // namespace

const std::vector<std::string>& SfcSupportedQualifiers() { return kQualifiers; }

bool SfcIsValidQualifier(const std::string& q) {
    for (const auto& s : kQualifiers)
        if (s == q) return true;
    return false;
}

// 大小写不敏感：工程文件里写 "il" 还是 "IL" 都是同一个语言（标识符本来就不区分大小写）
bool SfcIsValidActionLanguage(const std::string& lang) {
    if (lang.empty()) return true;   // 空 = 沿用默认（ST），旧工程与"没填"都算合法
    for (const std::string& want : kActionLangs) {
        if (want.size() != lang.size()) continue;
        bool same = true;
        for (std::size_t i = 0; i < want.size(); ++i)
            if (std::toupper(static_cast<unsigned char>(want[i])) !=
                std::toupper(static_cast<unsigned char>(lang[i]))) { same = false; break; }
        if (same) return true;
    }
    return false;
}

const std::vector<std::string>& SfcSupportedActionLanguages() { return kActionLangs; }

bool SfcIsTimedQualifier(const std::string& q) {
    for (const auto& s : kTimedQualifiers)
        if (s == q) return true;
    return false;
}

// Recursive collector behind SfcBreakpointKeys: steps then transitions at each diagram, descending
// into a macro step's sub-chart right after the step itself (the host's order, kept stable).
// pfx is the layer chain of the diagram being walked ("" at the root).
static void CollectSfcBreakpointKeys(const SfcChart& c, const std::string& pfx,
                                     std::vector<std::string>* out) {
    for (const auto& s : c.steps) {
        if (s.breakpoint && !s.breakpointOff) out->push_back(pfx + s.id);
        for (std::size_t ai = 0; ai < s.actions.size(); ++ai) {
            const auto& a = s.actions[ai];
            if (a.breakpoint && !a.breakpointOff)
                out->push_back(pfx + s.id + "#a" + std::to_string(ai));
        }
        if (!s.subchart.steps.empty()) CollectSfcBreakpointKeys(s.subchart, pfx + s.id + "/", out);
    }
    for (const auto& t : c.transitions)
        if (t.breakpoint && !t.breakpointOff) out->push_back(pfx + t.id);
}

std::vector<std::string> SfcBreakpointKeys(const SfcChart& chart) {
    std::vector<std::string> keys;
    CollectSfcBreakpointKeys(chart, std::string(), &keys);
    return keys;
}

nlohmann::json SfcToJson(const SfcChart& c) {
    nlohmann::json j;
    j["version"] = 2;
    nlohmann::json acts = nlohmann::json::array();
    for (const auto& a : c.actions) {
        nlohmann::json aj = {{"name", a.name}, {"body", a.body}};
        if (!IsDefaultStLang(a.language)) aj["lang"] = a.language;
        acts.push_back(std::move(aj));
    }
    j["actions"] = std::move(acts);
    nlohmann::json steps = nlohmann::json::array();
    for (const auto& s : c.steps) {
        nlohmann::json sj = {{"id", s.id}, {"name", s.name}, {"initial", s.initial},
                             {"x", s.x}, {"y", s.y}};
        // 终止步只在为真时写出：旧版本读不到该键 = false，语义不变
        if (s.final) sj["final"] = true;
        // 步超时与宏步：非默认（空）才写出 —— 旧版本读不到这些键，语义不变
        if (!s.timeout.empty()) sj["timeout"] = s.timeout;
        if (!s.timeoutFlag.empty()) sj["timeoutFlag"] = s.timeoutFlag;
        if (!s.minTime.empty()) sj["minTime"] = s.minTime;
        if (!s.entryAction.empty()) sj["entryAction"] = s.entryAction;
        if (!s.exitAction.empty()) sj["exitAction"] = s.exitAction;
        if (!s.subchart.steps.empty()) sj["subchart"] = SfcToJson(s.subchart);
        // breakpoint flags are written only when set: old projects lack the keys = no breakpoints, no semantic change
        if (s.breakpoint) sj["Breakpoint"] = true;
        if (s.breakpoint && s.breakpointOff) sj["BreakpointOff"] = true;
        // Element comment: sparse key (old projects read nothing = empty comment)
        if (!s.comment.empty()) sj["Comment"] = s.comment;
        nlohmann::json sa = nlohmann::json::array();
        // 原样写出：不支持的限定符由 SfcCompiler 报错，不在保存时静默删除动作
        for (const auto& a : s.actions) {
            nlohmann::json aj = {{"action", a.action}, {"q", a.qualifier}};
            // 定时量只在有值时写出：非定时限定符的空 time 不进文件（旧版本读它
            // 也只当空串，互不干扰）
            if (!a.time.empty()) aj["time"] = a.time;
            // 互锁/指示器：非默认才写出（增量字段，旧工程不受影响）
            if (!a.interlock.empty()) aj["interlock"] = a.interlock;
            if (!a.indicators.empty()) aj["indicators"] = a.indicators;
            // 内联体只在有值时写出（增量字段，旧工程不受影响）；body 非空时
            // action 可以是空串 —— 内联动作本来就没有名字
            if (!a.body.empty()) {
                aj["body"] = a.body;
                if (!IsDefaultStLang(a.language)) aj["lang"] = a.language;
            }
            if (a.breakpoint) aj["Breakpoint"] = true;
            if (a.breakpoint && a.breakpointOff) aj["BreakpointOff"] = true;
            sa.push_back(std::move(aj));
        }
        sj["actions"] = std::move(sa);
        steps.push_back(std::move(sj));
    }
    j["steps"] = std::move(steps);
    nlohmann::json trans = nlohmann::json::array();
    for (const auto& t : c.transitions) {
        // 并行分支：from/to 恒写数组（单端点也是长度 1 的数组）
        nlohmann::json froms = nlohmann::json::array();
        for (const auto& f : t.from) froms.push_back(f);
        nlohmann::json tos = nlohmann::json::array();
        for (const auto& tt : t.to) tos.push_back(tt);
        nlohmann::json tj = {{"id", t.id}, {"from", std::move(froms)},
                             {"to", std::move(tos)}, {"condition", t.condition}};
        // 优先级只在非 0 时写出：0 = 未指定，旧版本读不到该键时也是 0，互不干扰
        if (t.priority != 0) tj["priority"] = t.priority;
        // 条件语言：空或 ST 为默认（不写键，旧工程/旧版本互不干扰）；非默认才写
        if (!IsDefaultStLang(t.language)) tj["lang"] = t.language;
        // jump token: sparse key (old projects read nothing = false)
        if (t.jump) tj["jump"] = true;
        if (t.breakpoint) tj["Breakpoint"] = true;
        if (t.breakpoint && t.breakpointOff) tj["BreakpointOff"] = true;
        // Element comment: sparse key (old projects read nothing = empty comment)
        if (!t.comment.empty()) tj["Comment"] = t.comment;
        trans.push_back(std::move(tj));
    }
    j["transitions"] = std::move(trans);
    // 运行期标志配置（CODESYS SFC 对象的 Flags 表）：稀疏写出，旧工程没有该键
    // = 空表 = 全开（见 SfcChart::flags 的注释）。
    if (!c.flags.empty()) {
        nlohmann::json fl = nlohmann::json::object();
        for (const auto& kv : c.flags)
            fl[kv.first] = {{"use", kv.second.use}, {"declare", kv.second.declare}};
        j["flags"] = std::move(fl);
    }
    // 生成码选项：只在为真时写出（旧工程/旧版本读不到 = false，行为不变）。
    if (c.calcActiveTransOnly) j["CalcActiveTransOnly"] = true;
    return j;
}

bool SfcFromJson(const nlohmann::json& j, SfcChart& out, std::string& err) {
    out = SfcChart{};
    if (!j.is_object()) { err = "sfc: must be object"; return false; }
    // 生成码选项（CODESYS SFCProperty.CalcActiveTransOnly）：旧工程没有该键 = false。
    if (j.contains("CalcActiveTransOnly") && !j.at("CalcActiveTransOnly").is_boolean()) {
        err = "sfc.CalcActiveTransOnly: must be bool";
        return false;
    }
    out.calcActiveTransOnly = j.value("CalcActiveTransOnly", false);
    // 运行期标志配置：键必须是 FlagDefinition 的 15 个名字之一（拼错就是"存了却
    // 永远不生效"，宁可读盘时报出来）。use/declare 缺省 true —— 与"不写该键 =
    // 全开"同一口径，稀疏表里只写了一项时另一项不该意外变成关。
    if (j.contains("flags")) {
        if (!j.at("flags").is_object()) { err = "sfc.flags: must be object"; return false; }
        for (auto it = j.at("flags").begin(); it != j.at("flags").end(); ++it) {
            bool known = false;
            for (int fi = 0; fi < kSfcFlagCount; ++fi) {
                const char* fn = SfcFlagName(static_cast<SfcFlag>(fi));
                if (std::string(fn) == "MAX") continue;
                if (it.key() == fn) { known = true; break; }
            }
            if (!known) {
                err = "sfc.flags." + it.key() + ": 不是已知的 SFC 标志名";
                return false;
            }
            if (!it.value().is_object()) {
                err = "sfc.flags." + it.key() + ": must be object";
                return false;
            }
            SfcChart::FlagOption opt;
            opt.use = it.value().value("use", true);
            opt.declare = it.value().value("declare", true);
            out.flags[it.key()] = opt;
        }
    }
    if (j.contains("actions")) {
        if (!j.at("actions").is_array()) { err = "sfc.actions: must be array"; return false; }
        for (const auto& a : j.at("actions")) {
            if (!a.is_object()) { err = "sfc.actions[]: must be object"; return false; }
            SfcAction act;
            act.name = a.value("name", "");
            act.body = a.value("body", "");
            // 旧工程没有 lang 字段：按 ST 读，行为与之前逐字一致
            act.language = a.value("lang", std::string("ST"));
            if (act.name.empty()) { err = "sfc.actions[]: name required"; return false; }
            if (!SfcIsValidActionLanguage(act.language)) {
                std::string list;
                for (const std::string& l : kActionLangs)
                    list += (list.empty() ? std::string() : " / ") + l;
                err = "sfc.actions[" + act.name + "].lang: 动作 " + act.name + " 的语言 '" +
                      act.language + "' 不受支持（可用：" + list + "；不填按 ST）";
                return false;
            }
            out.actions.push_back(std::move(act));
        }
    }
    if (!j.contains("steps") || !j.at("steps").is_array()) {
        err = "sfc.steps: must be array";
        return false;
    }
    for (const auto& s : j.at("steps")) {
        if (!s.is_object()) { err = "sfc.steps[]: must be object"; return false; }
        SfcStep st;
        st.id = s.value("id", "");
        st.name = s.value("name", "");
        st.initial = s.value("initial", false);
        st.final = s.value("final", false);   // 旧文件没有该键 → false
        if (st.id.empty() || st.name.empty()) {
            err = "sfc.steps[]: id/name required";
            return false;
        }
        // 步超时与宏步（旧文件没有这些键 = 空/非宏步，语义不变）
        st.timeout = s.value("timeout", "");
        st.timeoutFlag = s.value("timeoutFlag", "");
        // MinTime + entry/exit actions (absent keys in old files = no limit /
        // none, semantics unchanged)
        st.minTime = s.value("minTime", "");
        st.entryAction = s.value("entryAction", "");
        st.exitAction = s.value("exitAction", "");
        // breakpoints (old files lack the keys = none); Off only means something on an already-set breakpoint
        st.breakpoint = s.value("Breakpoint", false);
        st.breakpointOff = st.breakpoint && s.value("BreakpointOff", false);
        st.comment = s.value("Comment", "");   // old files lack the key = empty
        if (s.contains("subchart")) {
            if (!s.at("subchart").is_object()) {
                err = "sfc.steps[].subchart: must be object";
                return false;
            }
            std::string subErr;
            if (!SfcFromJson(s.at("subchart"), st.subchart, subErr)) {
                err = "步 " + st.name + " 的子图: " + subErr;
                return false;
            }
        }
        if (s.contains("x") && s.at("x").is_number()) st.x = s.at("x").get<double>();
        if (s.contains("y") && s.at("y").is_number()) st.y = s.at("y").get<double>();
        if (s.contains("actions")) {
            if (!s.at("actions").is_array()) {
                err = "sfc.steps[].actions: must be array";
                return false;
            }
            for (const auto& a : s.at("actions")) {
                if (!a.is_object()) continue;
                SfcActionAssoc assoc;
                assoc.action = a.value("action", "");
                assoc.qualifier = a.value("q", "N");
                assoc.time = a.value("time", "");   // 旧文件没有该字段 → 空串
                assoc.body = a.value("body", "");   // 内联体（无则引用模式）
                assoc.language = a.value("lang", std::string("ST"));
                // 互锁/指示器（旧文件没有这些键 → 空。取值合法性连同"指示器必须
                // 是可写变量"一起交给 SfcCompiler 报错，理由同限定符）
                assoc.interlock = a.value("interlock", "");
                if (a.contains("indicators")) {
                    if (!a.at("indicators").is_array()) {
                        err = "sfc.steps[].actions[].indicators: must be array";
                        return false;
                    }
                    for (const auto& ind : a.at("indicators")) {
                        if (!ind.is_string()) {
                            err = "sfc.steps[].actions[].indicators[]: must be string";
                            return false;
                        }
                        std::string nm = ind.get<std::string>();
                        if (nm.empty()) {
                            err = "sfc.steps[].actions[].indicators[]: empty";
                            return false;
                        }
                        assoc.indicators.push_back(std::move(nm));
                    }
                }
                // 限定符是否受支持、定时量是否有值都不在此拦截：载入即整工程失败
                // 太重，交给 SfcCompiler 逐步报错（含步名/动作名上下文）。
                if (assoc.action.empty() && assoc.body.empty()) {
                    err = "sfc.steps[].actions[]: action 名不能为空（或写 body 内联体）";
                    return false;
                }
                if (!SfcIsValidActionLanguage(assoc.language)) {
                    std::string list;
                    for (const std::string& l : kActionLangs)
                        list += (list.empty() ? std::string() : " / ") + l;
                    err = "sfc.steps[].actions[].lang: 语言 '" + assoc.language +
                          "' 不受支持（可用：" + list + "；不填按 ST）";
                    return false;
                }
                assoc.breakpoint = a.value("Breakpoint", false);
                assoc.breakpointOff = assoc.breakpoint && a.value("BreakpointOff", false);
                st.actions.push_back(std::move(assoc));
            }
        }
        out.steps.push_back(std::move(st));
    }
    if (j.contains("transitions")) {
        if (!j.at("transitions").is_array()) {
            err = "sfc.transitions: must be array";
            return false;
        }
        // from/to 兼容两种形式：v1 字符串（单端点）/ v2 字符串数组（并行分支）
        auto parseEndpoints = [](const nlohmann::json& v,
                                 std::vector<std::string>* out,
                                 const char* what, std::string* err) -> bool {
            if (v.is_string()) {
                std::string s = v.get<std::string>();
                if (!s.empty()) out->push_back(std::move(s));
                return true;
            }
            if (!v.is_array()) {
                *err = std::string("sfc.transitions[].") + what + ": string or array required";
                return false;
            }
            for (const auto& e : v) {
                if (!e.is_string()) {
                    *err = std::string("sfc.transitions[].") + what + "[]: must be string";
                    return false;
                }
                std::string s = e.get<std::string>();
                if (s.empty()) {
                    *err = std::string("sfc.transitions[].") + what + "[]: empty";
                    return false;
                }
                out->push_back(std::move(s));
            }
            // 允许空 from/to（如未连线的裸转换），端点完整性由 SfcCompiler 统一校验
            return true;
        };
        for (const auto& t : j.at("transitions")) {
            if (!t.is_object()) { err = "sfc.transitions[]: must be object"; return false; }
            SfcTransition tr;
            tr.id = t.value("id", "");
            tr.condition = t.value("condition", "");
            // 旧文件没有 lang → "ST"，行为与之前逐字一致（那时条件只能写 ST）
            tr.language = t.value("lang", std::string("ST"));
            tr.jump = t.value("jump", false);
            tr.breakpoint = t.value("Breakpoint", false);
            tr.breakpointOff = tr.breakpoint && t.value("BreakpointOff", false);
            tr.comment = t.value("Comment", "");   // old files lack the key = empty
            if (!SfcIsValidActionLanguage(tr.language)) {
                std::string list;
                for (const std::string& l : kActionLangs)
                    list += (list.empty() ? std::string() : " / ") + l;
                err = "sfc.transitions[" + tr.id + "].lang: 转换条件 " + tr.id +
                      " 的语言 '" + tr.language + "' 不受支持（可用：" + list +
                      "；不填按 ST）";
                return false;
            }
            // 旧文件没有 priority → 0（未指定）。类型不对也不抛异常，当未指定
            if (t.contains("priority") && t.at("priority").is_number_integer())
                tr.priority = t.at("priority").get<int>();
            if (!t.contains("from") || !t.contains("to")) {
                err = "sfc.transitions[]: from/to required";
                return false;
            }
            if (!parseEndpoints(t.at("from"), &tr.from, "from", &err) ||
                !parseEndpoints(t.at("to"), &tr.to, "to", &err)) {
                return false;
            }
            out.transitions.push_back(std::move(tr));
        }
    }
    return true;
}

} // namespace ladderapp
