// ieccore：SFC 数据模型实现 —— JSON 序列化。
#include "ladderapp/iec/SfcModel.hpp"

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

nlohmann::json SfcToJson(const SfcChart& c) {
    nlohmann::json j;
    j["version"] = 2;
    nlohmann::json acts = nlohmann::json::array();
    for (const auto& a : c.actions)
        acts.push_back({{"name", a.name}, {"body", a.body},
                        {"lang", a.language.empty() ? std::string("ST") : a.language}});
    j["actions"] = std::move(acts);
    nlohmann::json steps = nlohmann::json::array();
    for (const auto& s : c.steps) {
        nlohmann::json sj = {{"id", s.id}, {"name", s.name}, {"initial", s.initial},
                             {"x", s.x}, {"y", s.y}};
        nlohmann::json sa = nlohmann::json::array();
        // 原样写出：不支持的限定符由 SfcCompiler 报错，不在保存时静默删除动作
        for (const auto& a : s.actions) {
            nlohmann::json aj = {{"action", a.action}, {"q", a.qualifier}};
            // 定时量只在有值时写出：非定时限定符的空 time 不进文件（旧版本读它
            // 也只当空串，互不干扰）
            if (!a.time.empty()) aj["time"] = a.time;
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
        trans.push_back(std::move(tj));
    }
    j["transitions"] = std::move(trans);
    return j;
}

bool SfcFromJson(const nlohmann::json& j, SfcChart& out, std::string& err) {
    out = SfcChart{};
    if (!j.is_object()) { err = "sfc: must be object"; return false; }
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
        if (st.id.empty() || st.name.empty()) {
            err = "sfc.steps[]: id/name required";
            return false;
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
                // 限定符是否受支持、定时量是否有值都不在此拦截：载入即整工程失败
                // 太重，交给 SfcCompiler 逐步报错（含步名/动作名上下文）。
                if (assoc.action.empty()) {
                    err = "sfc.steps[].actions[]: action 名不能为空";
                    return false;
                }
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
                if (s.empty()) { *err = std::string("sfc.transitions[].") + what + ": empty"; return false; }
                out->push_back(std::move(s));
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
            return out->empty() ? (*err = std::string("sfc.transitions[].") + what + ": empty", false)
                                : true;
        };
        for (const auto& t : j.at("transitions")) {
            if (!t.is_object()) { err = "sfc.transitions[]: must be object"; return false; }
            SfcTransition tr;
            tr.id = t.value("id", "");
            tr.condition = t.value("condition", "");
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
