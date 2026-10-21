#include "ladderapp/common/DeviceRepository.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>

#include <nlohmann/json.hpp>

namespace ladderapp {
namespace {

const char* kBuiltinId = "ladderapp.plc";

std::mutex g_mu;
std::vector<DeviceTypeInfo> g_types;    // built-ins + installed, rebuilt on refresh
std::vector<std::string> g_errors;      // files that could not be used
bool g_loaded = false;

std::string EnvOrEmpty(const char* name)
{
    const char* v = std::getenv(name);
    return v == nullptr ? std::string() : std::string(v);
}

std::string Trim(const std::string& s)
{
    size_t b = 0;
    size_t e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' ||
                     s[e - 1] == '\n'))
        --e;
    return s.substr(b, e - b);
}

const DeviceTypeInfo* FindLocked(const std::string& id)
{
    for (const auto& t : g_types)
        if (t.id == id) return &t;
    return nullptr;
}

bool IsParamKeyChar(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           c == '.' || c == '_' || c == '-';
}

// Integer text in the strict sense (no "1.5", no "1e3"): a parameter declared `int`
// whose default is written as 1.5 is a description bug, not something to round.
bool ParseIntText(const std::string& text, long long& out)
{
    const std::string s = Trim(text);
    if (s.empty()) return false;
    size_t i = 0;
    if (s[0] == '+' || s[0] == '-') i = 1;
    if (i >= s.size()) return false;
    for (size_t k = i; k < s.size(); ++k)
        if (s[k] < '0' || s[k] > '9') return false;
    try {
        out = std::stoll(s);
    } catch (const std::exception&) {
        return false;   // out of range for long long
    }
    return true;
}

bool ParseDoubleText(const std::string& text, double& out)
{
    const std::string s = Trim(text);
    if (s.empty()) return false;
    try {
        size_t used = 0;
        const double v = std::stod(s, &used);
        if (used != s.size()) return false;   // trailing junk ("12ms")
        out = v;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

std::string ParamDefaultText(const nlohmann::json& value, bool& ok)
{
    ok = true;
    if (value.is_boolean()) return value.get<bool>() ? "true" : "false";
    if (value.is_number_integer()) return std::to_string(value.get<long long>());
    if (value.is_number()) return value.dump();
    if (value.is_string()) return value.get<std::string>();
    ok = false;
    return {};
}

bool ParseParamDefs(const nlohmann::json& arr, std::vector<DeviceParamDef>& out,
                    std::string& err)
{
    if (!arr.is_array()) {
        err = "「params」必须是数组";
        return false;
    }
    for (size_t i = 0; i < arr.size(); ++i) {
        const std::string where = "params[" + std::to_string(i) + "]";
        if (!arr[i].is_object()) {
            err = where + ": 必须是对象";
            return false;
        }
        const nlohmann::json& pj = arr[i];
        for (auto it = pj.begin(); it != pj.end(); ++it) {
            const std::string k = it.key();
            if (k != "key" && k != "label" && k != "type" && k != "default" && k != "min" &&
                k != "max" && k != "unit" && k != "options" && k != "note") {
                err = where + ": 不认识的键「" + k + "」";
                return false;
            }
        }
        DeviceParamDef p;
        if (!pj.contains("key") || !pj.at("key").is_string()) {
            err = where + ": 缺少字符串「key」";
            return false;
        }
        p.key = Trim(pj.at("key").get<std::string>());
        if (p.key.empty()) {
            err = where + ": 「key」不能为空";
            return false;
        }
        // host/port are the address every controller has; a description cannot
        // redeclare them (the address is edited in its own row and is type-independent).
        if (p.key == "host" || p.key == "port") {
            err = where + ": 「" + p.key + "」是保留键（地址在属性页单独编辑）";
            return false;
        }
        for (char c : p.key) {
            if (!IsParamKeyChar(c)) {
                err = where + ": 「key」只能包含字母、数字、点、下划线与连字符";
                return false;
            }
        }
        for (const auto& prev : out) {
            if (prev.key == p.key) {
                err = where + ": 参数键「" + p.key + "」重了";
                return false;
            }
        }
        if (pj.contains("label")) {
            if (!pj.at("label").is_string()) {
                err = where + ": 「label」必须是字符串";
                return false;
            }
            p.label = Trim(pj.at("label").get<std::string>());
        }
        if (p.label.empty()) p.label = p.key;
        if (!pj.contains("type") || !pj.at("type").is_string() ||
            !DeviceParamTypeFromName(pj.at("type").get<std::string>(), p.type)) {
            err = where + ": 「type」必须是 int / float / bool / string / choice";
            return false;
        }
        if (pj.contains("unit")) {
            if (!pj.at("unit").is_string()) {
                err = where + ": 「unit」必须是字符串";
                return false;
            }
            p.unit = Trim(pj.at("unit").get<std::string>());
        }
        if (pj.contains("note")) {
            if (!pj.at("note").is_string()) {
                err = where + ": 「note」必须是字符串";
                return false;
            }
            p.note = pj.at("note").get<std::string>();
        }
        if (p.type == DeviceParamType::Choice) {
            if (!pj.contains("options") || !pj.at("options").is_array() ||
                pj.at("options").empty()) {
                err = where + ": choice 必须给出非空的「options」";
                return false;
            }
            for (const auto& o : pj.at("options")) {
                if (!o.is_string()) {
                    err = where + ": 「options」的元素必须是字符串";
                    return false;
                }
                const std::string opt = o.get<std::string>();
                if (opt.empty()) {
                    err = where + ": 「options」不能有空的选项";
                    return false;
                }
                for (const auto& prev : p.options) {
                    if (prev == opt) {
                        err = where + ": 选项「" + opt + "」重了";
                        return false;
                    }
                }
                p.options.push_back(opt);
            }
        } else if (pj.contains("options")) {
            err = where + ": 只有 choice 可以有「options」";
            return false;
        }
        // min/max only make sense for numbers; a text parameter with a range would be
        // a description bug that the property page could not enforce.
        const bool numeric = p.type == DeviceParamType::Int || p.type == DeviceParamType::Float;
        for (const char* bound : {"min", "max"}) {
            if (!pj.contains(bound)) continue;
            if (!numeric) {
                err = where + ": 只有 int / float 可以有「" + bound + "」";
                return false;
            }
            if (!pj.at(bound).is_number()) {
                err = where + ": 「" + std::string(bound) + "」必须是数字";
                return false;
            }
            const double v = pj.at(bound).get<double>();
            if (std::string(bound) == "min") {
                p.min = v;
                p.hasMin = true;
            } else {
                p.max = v;
                p.hasMax = true;
            }
        }
        if (p.hasMin && p.hasMax && p.min > p.max) {
            err = where + ": min 大于 max";
            return false;
        }
        // Default value: parsed here so a description cannot install a value the
        // property page would refuse to accept.
        if (pj.contains("default")) {
            bool ok = false;
            std::string text = ParamDefaultText(pj.at("default"), ok);
            if (!ok) {
                err = where + ": 「default」必须是数字 / 布尔 / 字符串";
                return false;
            }
            switch (p.type) {
                case DeviceParamType::Int: {
                    long long iv = 0;
                    if (!ParseIntText(text, iv)) {
                        err = where + ": default「" + text + "」不是整数";
                        return false;
                    }
                    text = std::to_string(iv);
                    break;
                }
                case DeviceParamType::Float: {
                    double dv = 0.0;
                    if (!ParseDoubleText(text, dv)) {
                        err = where + ": default「" + text + "」不是数字";
                        return false;
                    }
                    break;
                }
                case DeviceParamType::Bool:
                    if (text != "true" && text != "false") {
                        err = where + ": default「" + text + "」不是布尔值";
                        return false;
                    }
                    break;
                case DeviceParamType::Choice: {
                    bool found = false;
                    for (const auto& o : p.options)
                        if (o == text) found = true;
                    if (!found) {
                        err = where + ": default「" + text + "」不在 options 里";
                        return false;
                    }
                    break;
                }
                case DeviceParamType::Text:
                    break;
            }
            p.defaultValue = text;
        } else {
            p.defaultValue = p.type == DeviceParamType::Bool
                                 ? "false"
                                 : (p.type == DeviceParamType::Choice ? p.options.front()
                                                                      : (numeric ? "0" : ""));
        }
        out.push_back(std::move(p));
    }
    return true;
}

bool ReadFile(const std::filesystem::path& p, std::string& out, std::string& err)
{
    std::ifstream in(p, std::ios::binary);
    if (!in) {
        err = "无法读取文件";
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

// Rebuilds g_types from the built-in table plus the installed files. Assumes the lock
// is held (callers are the only two entry points below).
void RebuildLocked()
{
    g_types = BuiltinDeviceTypes();
    g_errors.clear();
    const std::string dir = DeviceRepositoryDir();
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) {
        g_loaded = true;
        return;   // no repository yet = only the built-ins; not an error
    }
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) break;
        if (!entry.is_regular_file(ec)) continue;
        if (entry.path().extension() == ".lddev") files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    for (const auto& f : files) {
        std::string text;
        std::string err;
        if (!ReadFile(f, text, err)) {
            g_errors.push_back(f.filename().string() + ": " + err);
            continue;
        }
        DeviceTypeInfo t;
        if (!ParseDeviceDescription(text, t, err)) {
            g_errors.push_back(f.filename().string() + ": " + err);
            continue;
        }
        if (FindLocked(t.id) != nullptr) {
            g_errors.push_back(f.filename().string() + ": 设备类型 id「" + t.id +
                               "」已被占用");
            continue;
        }
        t.builtin = false;
        g_types.push_back(std::move(t));
    }
    g_loaded = true;
}

void EnsureLoadedLocked()
{
    if (!g_loaded) RebuildLocked();
}

}  // namespace

const char* DeviceParamTypeName(DeviceParamType t)
{
    switch (t) {
        case DeviceParamType::Int: return "int";
        case DeviceParamType::Float: return "float";
        case DeviceParamType::Bool: return "bool";
        case DeviceParamType::Choice: return "choice";
        case DeviceParamType::Text: break;
    }
    return "string";
}

bool DeviceParamTypeFromName(const std::string& name, DeviceParamType& out)
{
    const std::string s = Trim(name);
    if (s == "int") { out = DeviceParamType::Int; return true; }
    if (s == "float") { out = DeviceParamType::Float; return true; }
    if (s == "bool") { out = DeviceParamType::Bool; return true; }
    if (s == "string" || s == "text") { out = DeviceParamType::Text; return true; }
    if (s == "choice" || s == "enum") { out = DeviceParamType::Choice; return true; }
    return false;
}

namespace {

std::string RangeText(const DeviceParamDef& p)
{
    if (p.hasMin && p.hasMax)
        return "范围 " + std::to_string(static_cast<long long>(p.min)) + ".." +
               std::to_string(static_cast<long long>(p.max));
    if (p.hasMin) return "下限 " + std::to_string(static_cast<long long>(p.min));
    return "上限 " + std::to_string(static_cast<long long>(p.max));
}

std::string ValueText(const nlohmann::json& v)
{
    if (v.is_string()) return v.get<std::string>();
    return v.dump();
}

}  // namespace

bool ValidateDeviceParams(const DeviceTypeInfo& type, const nlohmann::json& params,
                          std::string& err)
{
    err.clear();
    if (params.is_null()) return true;
    if (!params.is_object()) {
        err = "设备参数必须是对象";
        return false;
    }
    for (auto it = params.begin(); it != params.end(); ++it) {
        const std::string key = it.key();
        // The address is the one pair every controller has; it is edited in its own
        // row and is not part of any description's parameter table.
        if (key == "host") {
            if (!it->is_string()) {
                err = "设备地址「host」必须是字符串";
                return false;
            }
            continue;
        }
        if (key == "port") {
            if (!it->is_number_integer() || it->get<long long>() < 1 ||
                it->get<long long>() > 65535) {
                err = "设备端口「port」必须是 1..65535 的整数";
                return false;
            }
            continue;
        }
        const DeviceParamDef* def = nullptr;
        for (const auto& p : type.params) {
            if (p.key == key) {
                def = &p;
                break;
            }
        }
        if (def == nullptr) {
            err = "参数「" + key + "」不在设备描述「" + type.label + "」的参数表里";
            return false;
        }
        switch (def->type) {
            case DeviceParamType::Int: {
                if (!it->is_number_integer()) {
                    err = "参数「" + def->label + "」必须是整数";
                    return false;
                }
                const long long v = it->get<long long>();
                if ((def->hasMin && v < def->min) || (def->hasMax && v > def->max)) {
                    err = "参数「" + def->label + "」=" + std::to_string(v) + " 超出" +
                          RangeText(*def);
                    return false;
                }
                break;
            }
            case DeviceParamType::Float: {
                if (!it->is_number()) {
                    err = "参数「" + def->label + "」必须是数字";
                    return false;
                }
                const double v = it->get<double>();
                if ((def->hasMin && v < def->min) || (def->hasMax && v > def->max)) {
                    err = "参数「" + def->label + "」=" + ValueText(*it) + " 超出" +
                          RangeText(*def);
                    return false;
                }
                break;
            }
            case DeviceParamType::Bool:
                if (!it->is_boolean()) {
                    err = "参数「" + def->label + "」必须是布尔值";
                    return false;
                }
                break;
            case DeviceParamType::Text:
                if (!it->is_string()) {
                    err = "参数「" + def->label + "」必须是字符串";
                    return false;
                }
                break;
            case DeviceParamType::Choice: {
                if (!it->is_string()) {
                    err = "参数「" + def->label + "」必须是字符串";
                    return false;
                }
                const std::string v = it->get<std::string>();
                bool found = false;
                for (const auto& o : def->options)
                    if (o == v) found = true;
                if (!found) {
                    err = "参数「" + def->label + "」的值「" + v + "」不在可选值里";
                    return false;
                }
                break;
            }
        }
    }
    return true;
}

void NormalizeDeviceParams(const DeviceTypeInfo& type, nlohmann::json& params,
                           std::vector<std::string>* warnings)
{
    if (!params.is_object()) return;
    for (const auto& p : type.params) {
        auto it = params.find(p.key);
        if (it == params.end()) continue;
        if (p.type == DeviceParamType::Int || p.type == DeviceParamType::Float) {
            if (!it->is_number()) continue;   // wrong type is reported, not guessed
            const double v = it->get<double>();
            if (p.hasMin && v < p.min) {
                *it = p.type == DeviceParamType::Int
                          ? nlohmann::json(static_cast<long long>(p.min))
                          : nlohmann::json(p.min);
                if (warnings != nullptr)
                    warnings->push_back("设备参数「" + p.label + "」=" + ValueText(nlohmann::json(v)) +
                                        " 低于" + RangeText(p) + "，已按下限处理");
            } else if (p.hasMax && v > p.max) {
                *it = p.type == DeviceParamType::Int
                          ? nlohmann::json(static_cast<long long>(p.max))
                          : nlohmann::json(p.max);
                if (warnings != nullptr)
                    warnings->push_back("设备参数「" + p.label + "」=" + ValueText(nlohmann::json(v)) +
                                        " 高于" + RangeText(p) + "，已按上限处理");
            }
        } else if (p.type == DeviceParamType::Choice && it->is_string()) {
            const std::string v = it->get<std::string>();
            bool found = false;
            for (const auto& o : p.options)
                if (o == v) found = true;
            if (!found) {
                *it = p.defaultValue;
                if (warnings != nullptr)
                    warnings->push_back("设备参数「" + p.label + "」的值「" + v +
                                        "」已不在可选值里，改回默认「" + p.defaultValue + "」");
            }
        }
    }
}

const std::vector<DeviceTypeInfo>& BuiltinDeviceTypes()
{
    static const std::vector<DeviceTypeInfo> kBuiltin = {
        {kBuiltinId, "LadderApp 控制器", "LadderApp", "1.0.0.0", true,
         "本产品的 PLC 控制器：承载应用、任务与过程映像。", true},
    };
    return kBuiltin;
}

std::string DeviceRepositoryDir()
{
    const std::string override = EnvOrEmpty("LADDERAPP_DEVICE_REPO");
    if (!override.empty()) return override;
#ifdef _WIN32
    const std::string appdata = EnvOrEmpty("APPDATA");
    if (!appdata.empty())
        return (std::filesystem::path(appdata) / "LadderApp" / "DeviceRepository").string();
    return "DeviceRepository";
#else
    const std::string xdg = EnvOrEmpty("XDG_CONFIG_HOME");
    if (!xdg.empty())
        return (std::filesystem::path(xdg) / "LadderApp" / "DeviceRepository").string();
    const std::string home = EnvOrEmpty("HOME");
    if (!home.empty())
        return (std::filesystem::path(home) / ".config" / "LadderApp" /
                "DeviceRepository")
            .string();
    return "DeviceRepository";
#endif
}

std::vector<std::string> RefreshDeviceTypes()
{
    std::lock_guard<std::mutex> lock(g_mu);
    RebuildLocked();
    return g_errors;
}

const std::vector<DeviceTypeInfo>& DeviceTypes()
{
    std::lock_guard<std::mutex> lock(g_mu);
    EnsureLoadedLocked();
    return g_types;
}

const DeviceTypeInfo* FindDeviceType(const std::string& id)
{
    std::lock_guard<std::mutex> lock(g_mu);
    EnsureLoadedLocked();
    return FindLocked(id);
}

bool ParseDeviceDescription(const std::string& text, DeviceTypeInfo& out, std::string& err)
{
    err.clear();
    nlohmann::json j;
    try {
        j = nlohmann::json::parse(text);
    } catch (const std::exception& e) {
        err = std::string("不是合法 JSON：") + e.what();
        return false;
    }
    if (!j.is_object()) {
        err = "设备描述必须是一个 JSON 对象";
        return false;
    }
    // Strict on keys: a typo such as "vendorName" would otherwise install a
    // description whose vendor silently stays empty.
    for (auto it = j.begin(); it != j.end(); ++it) {
        const std::string k = it.key();
        if (k != "id" && k != "label" && k != "vendor" && k != "version" && k != "plc" &&
            k != "note" && k != "io" && k != "params") {
            err = "不认识的键「" + k + "」";
            return false;
        }
    }
    const auto str = [&](const char* key, bool required, std::string& dst) -> bool {
        if (!j.contains(key)) {
            if (required) {
                err = std::string("缺少「") + key + "」";
                return false;
            }
            return true;
        }
        if (!j.at(key).is_string()) {
            err = std::string("「") + key + "」必须是字符串";
            return false;
        }
        dst = Trim(j.at(key).get<std::string>());
        if (required && dst.empty()) {
            err = std::string("「") + key + "」不能为空";
            return false;
        }
        return true;
    };
    DeviceTypeInfo t;
    if (!str("id", true, t.id)) return false;
    if (!str("label", true, t.label)) return false;
    if (!str("vendor", true, t.vendor)) return false;
    if (!str("version", true, t.version)) return false;
    if (!str("note", false, t.note)) return false;
    if (j.contains("plc")) {
        if (!j.at("plc").is_boolean()) {
            err = "「plc」必须是布尔值";
            return false;
        }
        t.plc = j.at("plc").get<bool>();
    }
    // Process-image capacity (optional). A negative number is meaningless; 0 means
    // "not declared" and is the only value that disables the replace check.
    if (j.contains("io")) {
        if (!j.at("io").is_object()) {
            err = "「io」必须是对象";
            return false;
        }
        const nlohmann::json& io = j.at("io");
        for (auto it = io.begin(); it != io.end(); ++it) {
            const std::string k = it.key();
            if (k != "inputBytes" && k != "outputBytes") {
                err = "「io」里不认识的键「" + k + "」";
                return false;
            }
            if (!it->is_number_integer() || it->get<long long>() < 0) {
                err = "「io." + k + "」必须是非负整数";
                return false;
            }
        }
        if (io.contains("inputBytes"))
            t.inputBytes = static_cast<int>(io.at("inputBytes").get<long long>());
        if (io.contains("outputBytes"))
            t.outputBytes = static_cast<int>(io.at("outputBytes").get<long long>());
    }
    if (j.contains("params") && !j.at("params").is_null()) {
        std::string perr;
        if (!ParseParamDefs(j.at("params"), t.params, perr)) {
            err = perr;
            return false;
        }
    }
    // An id with whitespace would become a filename with whitespace and a type id that
    // is impossible to type on the command line; ids are dotted identifiers.
    for (char c : t.id) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
        if (!ok) {
            err = "「id」只能包含字母、数字、点、下划线与连字符";
            return false;
        }
    }
    t.builtin = false;
    out = std::move(t);
    return true;
}

bool InstallDeviceDescription(const std::string& file, std::string& err)
{
    err.clear();
    std::string text;
    if (!ReadFile(file, text, err)) {
        err = "无法读取 " + file + "：" + err;
        return false;
    }
    DeviceTypeInfo t;
    if (!ParseDeviceDescription(text, t, err)) {
        err = "设备描述无效：" + err;
        return false;
    }
    if (FindDeviceType(t.id) != nullptr) {
        err = "设备类型「" + t.id + "」已经存在（内置或已安装），不能重复安装";
        return false;
    }
    const std::filesystem::path dir = DeviceRepositoryDir();
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec) {
        err = "无法创建设备存储库目录：" + dir.string();
        return false;
    }
    const std::filesystem::path dst = dir / (t.id + ".lddev");
    std::filesystem::copy_file(file, dst, std::filesystem::copy_options::none, ec);
    if (ec) {
        err = "无法写入 " + dst.string() + "：" + ec.message();
        return false;
    }
    RefreshDeviceTypes();
    return true;
}

bool UninstallDeviceDescription(const std::string& id, std::string& err)
{
    err.clear();
    for (const auto& t : BuiltinDeviceTypes()) {
        if (t.id == id) {
            err = "内置设备类型不能卸载";
            return false;
        }
    }
    const std::filesystem::path dir = DeviceRepositoryDir();
    std::error_code ec;
    bool removed = false;
    if (std::filesystem::is_directory(dir, ec)) {
        std::vector<std::filesystem::path> hits;
        for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
            if (ec) break;
            if (!entry.is_regular_file(ec)) continue;
            if (entry.path().extension() != ".lddev") continue;
            std::string text;
            std::string readErr;
            if (!ReadFile(entry.path(), text, readErr)) continue;
            DeviceTypeInfo t;
            std::string parseErr;
            // A file that does not even parse cannot own the id; leave it alone.
            if (!ParseDeviceDescription(text, t, parseErr)) continue;
            if (t.id == id) hits.push_back(entry.path());
        }
        // Remove every file declaring the id: a leftover copy (same description
        // installed twice under different names) would otherwise resurrect the type
        // on the next refresh, and "uninstall" would look broken.
        for (const auto& p : hits) {
            std::filesystem::remove(p, ec);
            if (ec) {
                err = "无法删除 " + p.string() + "：" + ec.message();
                return false;
            }
            removed = true;
        }
    }
    if (!removed) {
        err = "没有安装设备类型「" + id + "」";
        return false;
    }
    RefreshDeviceTypes();
    return true;
}

}  // namespace ladderapp
