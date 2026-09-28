#include "ladderapp/common/IrModel.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace ladderapp {

nlohmann::json IrToJson(const IrProgram& p) {
    nlohmann::json j;
    j["version"] = p.version;
    j["cycleUs"] = p.cycleUs;
    nlohmann::json symbols = nlohmann::json::array();
    for (const auto& s : p.symbols)
        symbols.push_back({{"name", s.name}, {"type", s.type}});
    j["symbols"] = std::move(symbols);
    nlohmann::json ops = nlohmann::json::array();
    for (const auto& o : p.ops) {
        nlohmann::json e = {{"op", o.op}, {"name1", o.name1}, {"name2", o.name2},
                            {"name3", o.name3}};
        // 只有非整数形态才多写键：整数产物（含全部历史 .ldproj 的 ir 块）字节不变
        switch (o.literal.kind) {
        case IrValue::Kind::Real:
            e["literal"] = o.literal.d;
            e["literalKind"] = "real";
            break;
        case IrValue::Kind::Str:
            e["literal"] = o.literal.s;
            e["literalKind"] = "str";
            break;
        case IrValue::Kind::Int:
        default:
            e["literal"] = o.literal.i;
            break;
        }
        if (o.aux != 0) e["aux"] = o.aux;
        ops.push_back(std::move(e));
    }
    j["ops"] = std::move(ops);
    return j;
}

bool IrFromJson(const nlohmann::json& j, IrProgram& out, std::string& err) {
    out = IrProgram{};
    if (!j.is_object()) { err = "ir: not an object"; return false; }
    if (!j.contains("version")) { err = "ir.version: missing"; return false; }
    if (!j.at("version").is_number()) { err = "ir.version: not a number"; return false; }
    out.version = j.at("version").get<int>();
    if (!j.contains("cycleUs")) { err = "ir.cycleUs: missing"; return false; }
    if (!j.at("cycleUs").is_number()) { err = "ir.cycleUs: not a number"; return false; }
    out.cycleUs = j.at("cycleUs").get<int>();
    if (!j.contains("ops")) { err = "ir.ops: missing"; return false; }
    if (!j.at("ops").is_array()) { err = "ir.ops: not an array"; return false; }
    for (size_t i = 0; i < j.at("ops").size(); ++i) {
        const nlohmann::json& e = j.at("ops")[i];
        const std::string p = "ir.ops[" + std::to_string(i) + "]";
        if (!e.is_object()) { err = p + ": not an object"; return false; }
        if (!e.contains("op")) { err = p + ".op: missing"; return false; }
        if (!e.at("op").is_number()) { err = p + ".op: not a number"; return false; }
        IrOp op;
        op.op = e.at("op").get<int>();
        if (e.contains("name1") && e.at("name1").is_string())
            op.name1 = e.at("name1").get<std::string>();
        if (e.contains("name2") && e.at("name2").is_string())
            op.name2 = e.at("name2").get<std::string>();
        if (e.contains("name3") && e.at("name3").is_string())
            op.name3 = e.at("name3").get<std::string>();
        std::string litKind;
        if (e.contains("literalKind") && e.at("literalKind").is_string())
            litKind = e.at("literalKind").get<std::string>();
        if (e.contains("literal")) {
            if (litKind == "str" && e.at("literal").is_string())
                op.literal = IrValue::FromStr(e.at("literal").get<std::string>());
            else if (e.at("literal").is_number())
                op.literal = litKind == "real"
                    ? IrValue::FromReal(e.at("literal").get<double>())
                    : IrValue(e.at("literal").get<long long>());
        }
        if (e.contains("aux") && e.at("aux").is_number())
            op.aux = e.at("aux").get<long long>();
        out.ops.push_back(std::move(op));
    }
    if (j.contains("symbols")) {
        const nlohmann::json& syms = j.at("symbols");
        if (!syms.is_array()) { err = "ir.symbols: not an array"; return false; }
        for (size_t i = 0; i < syms.size(); ++i) {
            const nlohmann::json& e = syms[i];
            if (!e.is_object()) {
                err = "ir.symbols[" + std::to_string(i) + "]: not an object";
                return false;
            }
            IrSymbol s;
            if (e.contains("name") && e.at("name").is_string())
                s.name = e.at("name").get<std::string>();
            if (e.contains("type") && e.at("type").is_string())
                s.type = e.at("type").get<std::string>();
            out.symbols.push_back(std::move(s));
        }
    }
    err.clear();
    return true;
}

std::string ShortestRealText(double v) {
    if (std::isnan(v)) return "NaN";
    if (std::isinf(v)) return v > 0 ? "INF" : "-INF";
    char buf[40];
    for (int prec = 1; prec <= 17; ++prec) {
        std::snprintf(buf, sizeof buf, "%.*g", prec, v);
        if (std::strtod(buf, nullptr) == v) break;
    }
    return buf;
}

std::string FormatIecValueText(const IrValue& v, const std::string& iecType) {
    auto ci = [&iecType](const char* name) {
        size_t i = 0;
        for (; i < iecType.size() && name[i] != '\0'; ++i)
            if (std::toupper(static_cast<unsigned char>(iecType[i])) !=
                static_cast<unsigned char>(name[i])) return false;
        return i == iecType.size() && name[i] == '\0';
    };
    if (v.IsStr()) {
        // 字符串加引号显示：窄串 '…'、宽串 "…"（与源码字面量同一形态，
        // 空串显示成 ''/"", 而不是看起来像"没值"）
        const char q = ci("WSTRING") || ci("WCHAR") ? '"' : '\'';
        std::string out(1, q);
        out += v.AsStr();
        out += q;
        return out;
    }
    if (v.IsReal()) return ShortestRealText(v.AsReal());
    if (ci("BOOL")) return v.AsInt() != 0 ? "TRUE" : "FALSE";
    return std::to_string(v.AsInt());
}

} // namespace ladderapp
