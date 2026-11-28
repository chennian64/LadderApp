#include "ladderapp/common/IrModel.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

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
    // 归属表只在真有的时候写：整数产物与旧工程的 ir 块照旧字节不变
    if (!p.opOwners.empty()) {
        nlohmann::json owners = nlohmann::json::array();
        for (const auto& o : p.opOwners) owners.push_back(o);
        j["opOwners"] = std::move(owners);
    }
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
    // 元件归属表（可选，见 IrProgram::opOwners）：条数与 ops 不符就当没有这张表，
    // 绝不拿半张表去折断点坐标 —— 消费方（调试映射）会因此明说"这道画布没有归属表"，
    // 而不是安静地把断点落到别的指令上。
    if (j.contains("opOwners")) {
        if (!j.at("opOwners").is_array()) { err = "ir.opOwners: not an array"; return false; }
        const nlohmann::json& own = j.at("opOwners");
        if (own.size() == out.ops.size()) {
            for (size_t i = 0; i < own.size(); ++i)
                out.opOwners.push_back(own[i].is_string() ? own[i].get<std::string>()
                                                          : std::string());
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

namespace {

// 声明位宽（IEC 基本类型的固定位宽）：只列"位宽就是显示宽度"的那些整数/位串类型。
// 查不到（数组、结构体成员、字节地址串 %MW100、未标注类型）返回 0，
// 由调用方按"能容纳当前值的最小宽度"补零。
int DeclaredTypeBits(const std::string& iecType) {
    struct Ent { const char* name; int bits; };
    static const Ent table[] = {
        {"SINT", 8},    {"USINT", 8},   {"BYTE", 8},
        {"INT", 16},    {"UINT", 16},   {"WORD", 16},
        {"DINT", 32},   {"UDINT", 32},  {"DWORD", 32},
        {"LINT", 64},   {"ULINT", 64},  {"LWORD", 64},
    };
    for (const auto& e : table)
        if (iecType.size() == std::strlen(e.name)) {
            size_t i = 0;
            for (; i < iecType.size(); ++i)
                if (std::toupper(static_cast<unsigned char>(iecType[i])) !=
                    static_cast<unsigned char>(e.name[i]))
                    break;
            if (i == iecType.size()) return e.bits;
        }
    return 0;
}

// IEC 时间族：显示成十进制计数值（T#… 类的语义），进制切换对它无意义
bool IsTimeType(const std::string& iecType) {
    static const char* names[] = {"TIME",     "LTIME",   "DATE",   "LDATE",
                                 "TOD",      "LTOD",    "DT",     "LDT",
                                 "TIME_OF_DAY", "DATE_AND_TIME"};
    for (const char* n : names)
        if (iecType.size() == std::strlen(n)) {
            size_t i = 0;
            for (; i < iecType.size(); ++i)
                if (std::toupper(static_cast<unsigned char>(iecType[i])) !=
                    static_cast<unsigned char>(n[i]))
                    break;
            if (i == iecType.size()) return true;
        }
    return false;
}

// 负数（或超宽值）按 64 位补码铺开 —— 与运行期槽位宽度一致，避免
// "16#FFFFFFFF" 这种截断位数让人误判成 32 位量
int BitsForValue(long long v, int declaredBits) {
    if (declaredBits > 0) return declaredBits;
    if (v < 0) return 64;
    int bits = 1;
    while ((1LL << bits) - 1 < v && bits < 64) ++bits;
    return bits;
}

int g_displayRadix = 10;

}  // namespace

int DisplayRadix() { return g_displayRadix; }

void SetDisplayRadix(int radix) {
    if (radix == 10 || radix == 16 || radix == 2) g_displayRadix = radix;
}

std::string FormatIntRadix(long long v, int radix, const std::string& iecType) {
    if (radix != 16 && radix != 2) return std::to_string(v);
    const int bits = BitsForValue(v, DeclaredTypeBits(iecType));
    // 无符号域铺位串：CODESYS 里 BYTE/INT/DINT 等显示的是位模式，
    // 负数给的是补码位串，不是带符号的十进制补写
    unsigned long long u = static_cast<unsigned long long>(v);
    if (bits < 64) u &= (1ULL << bits) - 1ULL;
    if (radix == 16) {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%0*llX", (bits + 3) / 4, u);
        return "16#" + std::string(buf);
    }
    std::string out(bits, '0');
    for (int i = bits - 1; i >= 0; --i) {
        out[i] = (u & 1ULL) ? '1' : '0';
        u >>= 1;
    }
    return "2#" + out;
}

std::string FormatIecValueText(const IrValue& v, const std::string& iecType,
                               int radix) {
    const int r = radix > 0 ? radix : DisplayRadix();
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
    if (IsTimeType(iecType)) return std::to_string(v.AsInt());
    return FormatIntRadix(v.AsInt(), r, iecType);
}

} // namespace ladderapp
