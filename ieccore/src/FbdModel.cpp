// ieccore：FBD 数据模型实现 —— 块库定义与 JSON 序列化。
#include "ladderapp/iec/FbdModel.hpp"

#include <cctype>

namespace ladderapp {

namespace {
bool IEquals(const std::string& a, const char* b) {
    size_t i = 0;
    for (; i < a.size() && b[i] != '\0'; ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return a.size() == i && b[i] == '\0';
}
} // namespace

const std::vector<FbdBlockInfo>& FbdBlockLibrary() {
    static const std::vector<FbdBlockInfo> lib = {
        // 布尔逻辑
        {"AND",    "AND", 2, 1, true},
        {"OR",     "OR",  2, 1, true},
        {"XOR",    "XOR", 2, 1, true},
        {"NOT",    "NOT", 1, 1, true},
        // 算术
        {"ADD",    "+", 2, 1, false},
        {"SUB",    "-", 2, 1, false},
        {"MUL",    "*", 2, 1, false},
        {"DIV",    "/", 2, 1, false},
        {"MOD",    "MOD", 2, 1, false},
        {"MOVE",   "MOVE", 1, 1, false},
        // 比较（输出 0/1）
        {"EQ",     "=", 2, 1, true},
        {"NE",     "<>", 2, 1, true},
        {"GT",     ">", 2, 1, true},
        {"LT",     "<", 2, 1, true},
        {"GE",     ">=", 2, 1, true},
        {"LE",     "<=", 2, 1, true},
        // 定时器（PT 单位：ms，常数）
        {"TON",    "TON", 2, 2, true},
        {"TOF",    "TOF", 2, 2, true},
        // 计数器（PV 常数）
        {"CTU",    "CTU", 3, 2, true},
        {"CTD",    "CTD", 3, 2, true},
        // 边沿检测
        {"R_TRIG", "R_TRIG", 1, 1, true},
        {"F_TRIG", "F_TRIG", 1, 1, true},
    };
    return lib;
}

// 块类型大小写不敏感（IEC 标识符；编辑器产出的 JSON 为规范大写，
// 兼容手改工程文件的小写形式）
const FbdBlockInfo* FbdFindBlock(const std::string& type) {
    for (const auto& b : FbdBlockLibrary())
        if (IEquals(type, b.type)) return &b;
    return nullptr;
}

std::vector<std::string> FbdInputPins(const std::string& type) {
    const FbdBlockInfo* b = FbdFindBlock(type);
    if (b == nullptr) return {};
    if (IEquals(type, "TON") || IEquals(type, "TOF")) return {"IN", "PT"};
    if (IEquals(type, "CTU")) return {"CU", "R", "PV"};
    if (IEquals(type, "CTD")) return {"CD", "LD", "PV"};
    if (IEquals(type, "R_TRIG") || IEquals(type, "F_TRIG")) return {"CLK"};
    if (IEquals(type, "MOVE") || IEquals(type, "NOT")) return {"IN"};
    return {"IN1", "IN2"};
}

std::vector<std::string> FbdOutputPins(const std::string& type) {
    const FbdBlockInfo* b = FbdFindBlock(type);
    if (b == nullptr) return {};
    if (IEquals(type, "TON") || IEquals(type, "TOF")) return {"Q", "ET"};
    if (IEquals(type, "CTU") || IEquals(type, "CTD")) return {"Q", "CV"};
    return {"OUT"};
}

nlohmann::json FbdToJson(const FbdGraph& g) {
    nlohmann::json j;
    j["version"] = 1;
    nlohmann::json nodes = nlohmann::json::array();
    for (const auto& n : g.nodes) {
        nlohmann::json nj = {{"id", n.id}, {"kind", n.kind}};
        if (n.kind == "block") nj["blockType"] = n.blockType;
        if (!n.label.empty()) nj["label"] = n.label;
        if (n.kind == "const") nj["value"] = n.value;
        nj["x"] = n.x;
        nj["y"] = n.y;
        nodes.push_back(std::move(nj));
    }
    j["nodes"] = std::move(nodes);
    nlohmann::json edges = nlohmann::json::array();
    for (const auto& e : g.edges)
        edges.push_back({{"from", e.from}, {"fromPin", e.fromPin},
                         {"to", e.to}, {"toPin", e.toPin}});
    j["edges"] = std::move(edges);
    return j;
}

bool FbdFromJson(const nlohmann::json& j, FbdGraph& out, std::string& err) {
    out = FbdGraph{};
    if (!j.is_object()) { err = "fbd: must be object"; return false; }
    if (!j.contains("nodes") || !j.at("nodes").is_array()) {
        err = "fbd.nodes: must be array";
        return false;
    }
    for (const auto& n : j.at("nodes")) {
        if (!n.is_object()) { err = "fbd.nodes[]: must be object"; return false; }
        FbdNode node;
        node.id = n.value("id", "");
        node.kind = n.value("kind", "");
        if (node.id.empty() || node.kind.empty()) {
            err = "fbd.nodes[]: id/kind required";
            return false;
        }
        if (node.kind == "block") node.blockType = n.value("blockType", "");
        node.label = n.value("label", "");
        if (n.contains("value") && n.at("value").is_number())
            node.value = n.at("value").get<long long>();
        if (n.contains("x") && n.at("x").is_number()) node.x = n.at("x").get<double>();
        if (n.contains("y") && n.at("y").is_number()) node.y = n.at("y").get<double>();
        out.nodes.push_back(std::move(node));
    }
    if (j.contains("edges")) {
        if (!j.at("edges").is_array()) { err = "fbd.edges: must be array"; return false; }
        for (const auto& e : j.at("edges")) {
            if (!e.is_object()) { err = "fbd.edges[]: must be object"; return false; }
            FbdEdge edge;
            edge.from = e.value("from", "");
            edge.to = e.value("to", "");
            if (e.contains("fromPin") && e.at("fromPin").is_number())
                edge.fromPin = e.at("fromPin").get<int>();
            if (e.contains("toPin") && e.at("toPin").is_number())
                edge.toPin = e.at("toPin").get<int>();
            if (edge.from.empty() || edge.to.empty()) {
                err = "fbd.edges[]: from/to required";
                return false;
            }
            out.edges.push_back(std::move(edge));
        }
    }
    return true;
}

} // namespace ladderapp
