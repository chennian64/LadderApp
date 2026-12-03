#include "ladderapp/common/ProjectDoc.hpp"
#include "ladderapp/common/AccessControl.hpp"
#include "ladderapp/common/ExprEval.hpp"
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <set>
#include <sstream>

namespace ladderapp {

const char* TaskTypeName(TaskType t) {
    switch (t) {
        case TaskType::Cyclic:        return "cyclic";
        case TaskType::Freewheeling:  return "freewheeling";
        case TaskType::Event:         return "event";
        case TaskType::ExternalEvent: return "external";
        case TaskType::Status:        return "status";
    }
    return "cyclic";
}

bool TaskTypeFromName(const std::string& s, TaskType& out) {
    std::string low;
    low.reserve(s.size());
    for (unsigned char ch : s) low += static_cast<char>(std::tolower(ch));
    if (low == "cyclic")       { out = TaskType::Cyclic;        return true; }
    if (low == "freewheeling") { out = TaskType::Freewheeling;  return true; }
    if (low == "event")        { out = TaskType::Event;         return true; }
    if (low == "external")     { out = TaskType::ExternalEvent; return true; }
    if (low == "status")       { out = TaskType::Status;        return true; }
    return false;
}


namespace {

// IEC 标识符不区分大小写：符号配置里的 exclude 与声明名比较必须同一条口径，
// 否则"勾掉 Tank"对 "tank" 不生效，而界面上看起来是同一个名字。
std::string LowerAscii(const std::string& s) {
    std::string low;
    low.reserve(s.size());
    for (unsigned char ch : s) low += static_cast<char>(std::tolower(ch));
    return low;
}

// 首尾空白裁掉：工程文件可能被手工编辑过，" Tank" 与 "Tank" 在界面上是同一个
// 名字，在字符串比较里却是两个 —— 这种差一个空格的 exclude 条目永远不生效，
// 而用户看不出为什么"勾了没反应"。
std::string TrimAscii(const std::string& s) {
    std::size_t b = 0;
    std::size_t e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

// 带字段路径的字段读取助手：缺失用默认值，类型错误写 err 返回 false。
bool ReadInt(const nlohmann::json& obj, const char* key, int def, int& out,
             const std::string& path, std::string& err) {
    if (!obj.contains(key)) { out = def; return true; }
    const nlohmann::json& v = obj.at(key);
    if (!v.is_number()) { err = path + "." + key + ": not a number"; return false; }
    out = v.get<int>();
    return true;
}

bool ReadUint(const nlohmann::json& obj, const char* key, unsigned def, unsigned& out,
              const std::string& path, std::string& err) {
    if (!obj.contains(key)) { out = def; return true; }
    const nlohmann::json& v = obj.at(key);
    if (!v.is_number()) { err = path + "." + key + ": not a number"; return false; }
    out = v.get<unsigned>();
    return true;
}

// 宽整数读取（记忆区容量用 long long；读成 int 会在 >2GB 时静默溢出成负数）
bool ReadInt64(const nlohmann::json& obj, const char* key, long long def, long long& out,
               const std::string& path, std::string& err) {
    if (!obj.contains(key)) { out = def; return true; }
    const nlohmann::json& v = obj.at(key);
    if (!v.is_number()) { err = path + "." + key + ": not a number"; return false; }
    out = v.get<long long>();
    return true;
}

// LREAL 字段读取（凸轮点/MC 工程单位；缺省 0.0）
bool ReadDouble(const nlohmann::json& obj, const char* key, double def, double& out,
                const std::string& path, std::string& err) {
    if (!obj.contains(key)) { out = def; return true; }
    const nlohmann::json& v = obj.at(key);
    if (!v.is_number()) { err = path + "." + key + ": not a number"; return false; }
    out = v.get<double>();
    return true;
}

// 可选字段：缺失或类型不对就保持目标原值（即默认值），老工程照读
void ReadOptStr(const nlohmann::json& e, const char* key, std::string& out) {
    if (e.contains(key) && e.at(key).is_string()) out = e.at(key).get<std::string>();
}
void ReadOptBool(const nlohmann::json& e, const char* key, bool& out) {
    if (e.contains(key) && e.at(key).is_boolean()) out = e.at(key).get<bool>();
}

bool ReadString(const nlohmann::json& obj, const char* key, const std::string& def,
                std::string& out, const std::string& path, std::string& err) {
    if (!obj.contains(key)) { out = def; return true; }
    const nlohmann::json& v = obj.at(key);
    if (!v.is_string()) { err = path + "." + key + ": not a string"; return false; }
    out = v.get<std::string>();
    return true;
}

nlohmann::json IoToJson(const IoConfig& io) {
    nlohmann::json j;
    j["mode"] = io.mode;
    j["inputBytes"] = io.inputBytes;
    j["outputBytes"] = io.outputBytes;
    nlohmann::json map = nlohmann::json::array();
    for (const auto& e : io.map) {
        map.push_back({
            {"dir", e.input ? "in" : "out"},
            {"slave", e.slave},
            {"slaveByte", e.slaveByte},
            {"imageByte", e.imageByte},
            {"count", e.count},
        });
    }
    j["map"] = std::move(map);
    return j;
}

bool LoadIo(const nlohmann::json& v, IoConfig& out, std::string& err) {
    if (!v.is_object()) { err = "ldproj.io: not an object"; return false; }
    if (!ReadString(v, "mode", "virtual", out.mode, "ldproj.io", err)) return false;
    if (!IoConfig::IsMode(out.mode)) {
        err = "ldproj.io.mode: unknown value '" + out.mode +
              "'（可用 " + std::string(IoConfig::ModesText()) + "）";
        return false;
    }
    if (!ReadInt(v, "inputBytes", 16, out.inputBytes, "ldproj.io", err)) return false;
    if (!ReadInt(v, "outputBytes", 16, out.outputBytes, "ldproj.io", err)) return false;
    if (out.inputBytes < 0 || out.inputBytes > IoConfig::kBytesMax ||
        out.outputBytes < 0 || out.outputBytes > IoConfig::kBytesMax) {
        err = "ldproj.io: inputBytes/outputBytes 必须在 0.." +
              std::to_string(IoConfig::kBytesMax) + " 之间";
        return false;
    }
    if (v.contains("map")) {
        if (!v.at("map").is_array()) { err = "ldproj.io.map: must be array"; return false; }
        const nlohmann::json& map = v.at("map");
        for (size_t i = 0; i < map.size(); ++i) {
            const nlohmann::json& e = map[i];
            const std::string p = "ldproj.io.map[" + std::to_string(i) + "]";
            if (!e.is_object()) { err = p + ": not an object"; return false; }
            IoMapEntry m;
            std::string dir;
            if (!ReadString(e, "dir", "in", dir, p, err)) return false;
            if (dir != "in" && dir != "out") {
                err = p + ".dir: 只能是 in 或 out（收到 '" + dir + "'）";
                return false;
            }
            m.input = dir == "in";
            if (!ReadInt(e, "slave", 0, m.slave, p, err)) return false;
            if (!ReadInt(e, "slaveByte", 0, m.slaveByte, p, err)) return false;
            if (!ReadInt(e, "imageByte", 0, m.imageByte, p, err)) return false;
            if (!ReadInt(e, "count", 1, m.count, p, err)) return false;
            if (m.slave < 0 || m.slaveByte < 0 || m.imageByte < 0 || m.count <= 0) {
                err = p + ": slave/slaveByte/imageByte 不能为负，count 必须 > 0";
                return false;
            }
            const int cap = m.input ? out.inputBytes : out.outputBytes;
            if (m.imageByte + m.count > cap) {
                err = p + ": 映像字节 " + std::to_string(m.imageByte) + "+" +
                      std::to_string(m.count) + " 超出 "
                      + (m.input ? "inputBytes" : "outputBytes") + " = " +
                      std::to_string(cap);
                return false;
            }
            for (const auto& prev : out.map) {   // 同方向字节区间不得重叠
                if (prev.input != m.input) continue;
                const int a0 = prev.imageByte, a1 = prev.imageByte + prev.count;
                const int b0 = m.imageByte, b1 = m.imageByte + m.count;
                if (a0 < b1 && b0 < a1) {
                    err = p + ": 映像字节 " + std::to_string(b0) + ".." +
                          std::to_string(b1 - 1) + " 已被前面一条映射占用（" +
                          std::to_string(a0) + ".." + std::to_string(a1 - 1) + "）";
                    return false;
                }
            }
            out.map.push_back(m);
        }
    }
    return true;
}

// 记忆区的 JSON 助手（与上面同文件其余序列化助手同一口径）：MemoryToJson /
// LoadMemory 只在本文件使用，给内部链接（沿用第 8 行开着的匿名命名空间）。
nlohmann::json MemoryToJson(const MemoryConfig& m) {
    nlohmann::json j;
    j["programBytes"] = m.programBytes;
    j["dataBytes"]    = m.dataBytes;
    j["retainBytes"]  = m.retainBytes;
    j["memBytes"]     = m.memBytes;
    j["inputBytes"]   = m.inputBytes;
    j["outputBytes"]  = m.outputBytes;
    return j;
}

bool LoadMemory(const nlohmann::json& v, MemoryConfig& out, std::string& err) {
    if (!v.is_object()) { err = "ldproj.memory: not an object"; return false; }
    if (!ReadInt64(v, "programBytes", out.programBytes, out.programBytes, "ldproj.memory", err))
        return false;
    if (!ReadInt64(v, "dataBytes", out.dataBytes, out.dataBytes, "ldproj.memory", err))
        return false;
    if (!ReadInt64(v, "retainBytes", out.retainBytes, out.retainBytes, "ldproj.memory", err))
        return false;
    if (!ReadInt64(v, "memBytes", out.memBytes, out.memBytes, "ldproj.memory", err))
        return false;
    if (!ReadInt64(v, "inputBytes", out.inputBytes, out.inputBytes, "ldproj.memory", err))
        return false;
    if (!ReadInt64(v, "outputBytes", out.outputBytes, out.outputBytes, "ldproj.memory", err))
        return false;
    for (int a = 0; a < MemoryConfig::kAreaCount; ++a) {
        const long long b = out.Bytes(static_cast<MemoryConfig::Area>(a));
        if (b < 0 || b > MemoryConfig::kBytesMax) {
            err = std::string("ldproj.memory.") + MemoryConfig::AreaName(
                      static_cast<MemoryConfig::Area>(a)) + ": 容量必须在 0.." +
                  std::to_string(MemoryConfig::kBytesMax) + " 之间（收到 " +
                  std::to_string(b) + "）";
            return false;
        }
    }
    return true;
}

// 本地高速IO 组态的成员函数定义必须在**命名空间 ladderapp 的文件作用域**里：
// 放进上面那个匿名命名空间会直接编译不过（C2888：不能在外层命名空间的成员定义
// 上一层嵌套）。所以这里先收掉匿名命名空间，定义完再重新打开。
}  // namespace

// ---- 本地高速IO 组态（方法实现在头文件结构体之后集中放这里，与 MemoryConfig 同规）----
bool LocalHsioConfig::IsDefault() const {
    for (int i = 0; i < kHscCount; ++i)
        if (hsc[i]) return false;
    for (int i = 0; i < kPwmCount; ++i)
        // 频率/占空比只有通道开着才有意义：通道关着随便填都不算碰过组态
        if (pwm[i]) return false;
    for (int i = 0; i < kYCount; ++i)
        if (yPreset[i]) return false;
    return generalFilterMs == 10 && highSpeedFilterNs200 == 1 && holdOnStop;
}

bool LocalHsioConfig::XClaimedByHsc(int i) const {
    return i >= 0 && i < kHscCount && hsc[i];   // 通道 i 固定占用 X i
}

bool LocalHsioConfig::YClaimedByPwm(int i) const {
    for (int j = 0; j < kPwmCount; ++j)
        if (pwm[j] && kPwmOutput[j] == i) return true;
    return false;
}

namespace {

nlohmann::json EtherCatToJson(const EtherCatConfig& ec) {
    nlohmann::json j;
    j["cycleUs"] = ec.cycleUs;
    nlohmann::json axes = nlohmann::json::array();
    for (const auto& a : ec.axes) {
        axes.push_back({
            {"name", a.name},
            {"slave", a.slave},
            {"mode", a.mode},
            {"home", {
                {"method", a.home.method},
                {"speedSwitch", a.home.speedSwitch},
                {"speedZero", a.home.speedZero},
                {"acc", a.home.acc}}},
            {"countsPerUnitNum", a.countsPerUnitNum},
            {"countsPerUnitDen", a.countsPerUnitDen},
            {"unit", a.unit},
        });
    }
    j["axes"] = std::move(axes);
    nlohmann::json groups = nlohmann::json::array();
    for (const auto& g : ec.groups)
        groups.push_back({{"name", g.name}, {"axes", g.axes}});
    j["groups"] = std::move(groups);
    nlohmann::json camTables = nlohmann::json::array();
    for (const auto& t : ec.camTables) {
        nlohmann::json pts = nlohmann::json::array();
        for (const auto& p : t.points)
            pts.push_back({{"master", p.master}, {"slave", p.slave}});
        camTables.push_back(
            {{"name", t.name}, {"periodic", t.periodic}, {"points", std::move(pts)}});
    }
    j["camTables"] = std::move(camTables);
    nlohmann::json bits = nlohmann::json::array();
    for (const auto& b : ec.ioBits) {
        nlohmann::json e = {
            {"name", b.name},
            {"slave", b.slave},
            {"idx", b.idx},
            {"dir", b.input ? "in" : "out"},
        };
        // 稀疏落盘：位宽 1（BOOL，默认）不写，老版本读回来行为不变；
        // 只有 >1 的整型通道才带 bits 键。写侧同样夹到 1..32 —— 与读侧的上限一致，
        // 免得内存里一个越界值把工程写成"自己读不回来"的形状。
        if (b.bits > 1) e["bits"] = b.bits > 32 ? 32 : b.bits;
        bits.push_back(std::move(e));
    }
    j["ioBits"] = std::move(bits);
    if (!ec.esiDevices.empty()) {
        nlohmann::json esi = nlohmann::json::array();
        for (const auto& d : ec.esiDevices) {
            // 只写非空/非零字段：老版本工程读回来不受影响，新字段也不灌一堆空串
            nlohmann::json e = {
                {"slave", d.slave},
                {"name", d.name},
                {"type", d.type},
                {"file", d.file},
            };
            if (!d.vendor.empty()) e["vendor"] = d.vendor;
            if (!d.kind.empty()) e["kind"] = d.kind;
            if (d.productCode != 0) e["productCode"] = d.productCode;
            if (!d.revisionNo.empty()) e["revisionNo"] = d.revisionNo;
            esi.push_back(std::move(e));
        }
        j["esiDevices"] = std::move(esi);
    }
    return j;
}

bool LoadEtherCat(const nlohmann::json& ec, EtherCatConfig& out, std::string& err,
                  std::vector<std::string>* warn = nullptr) {
    // 可选字段超出模型上限时按上限夹住并点名，不要让整份工程读不进来。
    auto Note = [warn](const std::string& text) {
        if (warn != nullptr) warn->push_back(text);
    };
    if (!ec.is_object()) { err = "ldproj.ethercat: must be object"; return false; }
    if (!ReadInt(ec, "cycleUs", 1000, out.cycleUs, "ldproj.ethercat", err)) return false;
    if (ec.contains("axes")) {
        const nlohmann::json& axes = ec.at("axes");
        if (!axes.is_array()) { err = "ldproj.ethercat.axes: must be array"; return false; }
        for (size_t i = 0; i < axes.size(); ++i) {
            const nlohmann::json& a = axes[i];
            const std::string p = "ldproj.ethercat.axes[" + std::to_string(i) + "]";
            if (!a.is_object()) { err = p + ": must be object"; return false; }
            AxisConfig axis;
            if (!ReadString(a, "name", "AX0", axis.name, p, err)) return false;
            if (!ReadInt(a, "slave", 1, axis.slave, p, err)) return false;
            if (!ReadInt(a, "mode", 1, axis.mode, p, err)) return false;
            if (a.contains("home")) {
                const nlohmann::json& h = a.at("home");
                if (!h.is_object()) { err = p + ".home: must be object"; return false; }
                if (!ReadInt(h, "method", 1, axis.home.method, p + ".home", err)) return false;
                if (!ReadUint(h, "speedSwitch", 1000, axis.home.speedSwitch, p + ".home", err)) return false;
                if (!ReadUint(h, "speedZero", 100, axis.home.speedZero, p + ".home", err)) return false;
                if (!ReadUint(h, "acc", 1000, axis.home.acc, p + ".home", err)) return false;
            }
            if (!ReadInt64(a, "countsPerUnitNum", 1, axis.countsPerUnitNum, p, err)) return false;
            if (!ReadInt64(a, "countsPerUnitDen", 1, axis.countsPerUnitDen, p, err)) return false;
            if (!ReadString(a, "unit", "pulse", axis.unit, p, err)) return false;
            out.axes.push_back(std::move(axis));
        }
    }
    // 轴组（MC_*；可选，缺省 = 无轴组）
    if (ec.contains("groups")) {
        const nlohmann::json& groups = ec.at("groups");
        if (!groups.is_array()) { err = "ldproj.ethercat.groups: must be array"; return false; }
        for (size_t i = 0; i < groups.size(); ++i) {
            const nlohmann::json& g = groups[i];
            const std::string p = "ldproj.ethercat.groups[" + std::to_string(i) + "]";
            if (!g.is_object()) { err = p + ": must be object"; return false; }
            AxisGroupConfig group;
            if (!ReadString(g, "name", "", group.name, p, err)) return false;
            if (g.contains("axes")) {
                const nlohmann::json& ax = g.at("axes");
                if (!ax.is_array()) { err = p + ".axes: must be array"; return false; }
                for (const auto& id : ax) {
                    if (!id.is_number()) { err = p + ".axes: must be numbers"; return false; }
                    group.axes.push_back(id.get<int>());
                }
            }
            out.groups.push_back(std::move(group));
        }
    }
    // 凸轮表（MC_CamTableSelect；可选，缺省 = 无凸轮表）
    if (ec.contains("camTables")) {
        const nlohmann::json& tables = ec.at("camTables");
        if (!tables.is_array()) { err = "ldproj.ethercat.camTables: must be array"; return false; }
        for (size_t i = 0; i < tables.size(); ++i) {
            const nlohmann::json& t = tables[i];
            const std::string p = "ldproj.ethercat.camTables[" + std::to_string(i) + "]";
            if (!t.is_object()) { err = p + ": must be object"; return false; }
            CamTableConfig table;
            if (!ReadString(t, "name", "", table.name, p, err)) return false;
            if (t.contains("periodic")) {
                if (!t.at("periodic").is_boolean()) {
                    err = p + ".periodic: must be boolean";
                    return false;
                }
                table.periodic = t.at("periodic").get<bool>();
            }
            if (t.contains("points")) {
                const nlohmann::json& pts = t.at("points");
                if (!pts.is_array()) { err = p + ".points: must be array"; return false; }
                for (size_t k = 0; k < pts.size(); ++k) {
                    const nlohmann::json& q = pts[k];
                    const std::string pp = p + ".points[" + std::to_string(k) + "]";
                    if (!q.is_object()) { err = pp + ": must be object"; return false; }
                    CamPoint point;
                    if (!ReadDouble(q, "master", 0.0, point.master, pp, err)) return false;
                    if (!ReadDouble(q, "slave", 0.0, point.slave, pp, err)) return false;
                    table.points.push_back(point);
                }
            }
            out.camTables.push_back(std::move(table));
        }
    }
    if (ec.contains("ioBits")) {
        const nlohmann::json& bits = ec.at("ioBits");
        if (!bits.is_array()) { err = "ldproj.ethercat.ioBits: must be array"; return false; }
        for (size_t i = 0; i < bits.size(); ++i) {
            const nlohmann::json& b = bits[i];
            const std::string p = "ldproj.ethercat.ioBits[" + std::to_string(i) + "]";
            if (!b.is_object()) { err = p + ": must be object"; return false; }
            IoBitConfig bit;
            if (!ReadString(b, "name", "", bit.name, p, err)) return false;
            if (!ReadInt(b, "slave", 0, bit.slave, p, err)) return false;
            if (!ReadInt(b, "idx", 0, bit.idx, p, err)) return false;
            if (b.contains("dir")) {
                const nlohmann::json& d = b.at("dir");
                if (!d.is_string() || (d.get<std::string>() != "in" && d.get<std::string>() != "out")) {
                    err = p + ".dir: must be \"in\" or \"out\"";
                    return false;
                }
                bit.input = (d.get<std::string>() == "in");
            }
            // bits 是可选的位宽（缺省 1 = BOOL 位通道，老工程不带这个键）。
            // 上限 32：IEC 直接地址只有 %X/%B/%W/%D 四档尺寸，没有 8 字节这一档，
            // 64 位过程数据绑不进过程映像。超出的一律夹住并点名 —— 以前这里直接
            // return false，而对话框却允许填 64，于是"存进去的工程再也打不开"。
            if (b.contains("bits")) {
                if (!ReadInt(b, "bits", 1, bit.bits, p, err)) return false;
                if (bit.bits > 32) {
                    Note("ioBits '" + bit.name + "' 位宽 " + std::to_string(bit.bits) +
                         " 超出过程映像上限，按 32 位绑定（高 " +
                         std::to_string(bit.bits - 32) + " 位不映射）");
                    bit.bits = 32;
                } else if (bit.bits < 1) {
                    Note("ioBits '" + bit.name + "' 位宽 " + std::to_string(bit.bits) +
                         " 非法，按位通道（1 位）装载");
                    bit.bits = 1;
                }
            }
            out.ioBits.push_back(std::move(bit));
        }
    }
    if (ec.contains("esiDevices")) {
        const nlohmann::json& esi = ec.at("esiDevices");
        if (!esi.is_array()) {
            err = "ldproj.ethercat.esiDevices: must be array";
            return false;
        }
        for (size_t i = 0; i < esi.size(); ++i) {
            const nlohmann::json& d = esi[i];
            const std::string p = "ldproj.ethercat.esiDevices[" + std::to_string(i) + "]";
            if (!d.is_object()) { err = p + ": must be object"; return false; }
            EsiDeviceRef ref;
            if (!ReadInt(d, "slave", 1, ref.slave, p, err)) return false;
            if (!ReadString(d, "name", "", ref.name, p, err)) return false;
            if (!ReadString(d, "type", "", ref.type, p, err)) return false;
            if (!ReadString(d, "file", "", ref.file, p, err)) return false;
            // 拓扑字段（老工程没有）：厂商/类别/产品码/版本，缺省即空
            ReadOptStr(d, "vendor", ref.vendor);
            ReadOptStr(d, "kind", ref.kind);
            ReadOptStr(d, "revisionNo", ref.revisionNo);
            if (d.contains("productCode")) {
                if (!ReadUint(d, "productCode", 0, ref.productCode, p, err)) return false;
            }
            if (!ref.kind.empty() && !IsEcatKindName(ref.kind)) {
                err = p + ".kind: 未知类别 \"" + ref.kind + "\"（可用：coupler/di/do/io/ai/ao/drive/other）";
                return false;
            }
            out.esiDevices.push_back(std::move(ref));
        }
    }
    return true;
}

// ---- 网络组态：串口 / 以太网端口与内置服务端口 ----
nlohmann::json SerialPortToJson(const SerialPortConfig& p) {
    nlohmann::json j = {{"id", p.id}, {"type", p.type}};
    if (!p.protocols.empty()) j["protocols"] = p.protocols;
    j["baud"] = p.baud;
    j["parity"] = p.parity;
    j["dataBits"] = p.dataBits;
    j["stopBits"] = p.stopBits;
    j["unitId"] = p.unitId;
    j["responseTimeoutMs"] = p.responseTimeoutMs;
    j["interFrameDelayMs"] = p.interFrameDelayMs;
    return j;
}

nlohmann::json EtherPortToJson(const EthernetPortConfig& p) {
    nlohmann::json j = {{"id", p.id}, {"dhcp", p.dhcp}, {"ip", p.ip}};
    if (!p.mask.empty()) j["mask"] = p.mask;
    if (!p.gateway.empty()) j["gateway"] = p.gateway;
    if (!p.peerIp.empty()) j["peerIp"] = p.peerIp;
    if (!p.protocols.empty()) j["protocols"] = p.protocols;
    j["tcpPort"] = p.tcpPort;
    j["unitId"] = p.unitId;
    j["timeoutMs"] = p.timeoutMs;
    return j;
}

// 读协议名数组：认不出的协议名一律丢弃（名单在 NetworkConfig::Is*Protocol）
bool ReadProtocols(const nlohmann::json& e, const char* key,
                   const std::vector<std::string>& defaults,
                   std::vector<std::string>& out, const std::string& path,
                   std::string& err) {
    if (!e.contains(key)) { out = defaults; return true; }
    const nlohmann::json& a = e.at(key);
    if (!a.is_array()) { err = path + "." + key + ": must be array"; return false; }
    for (const auto& v : a) {
        if (!v.is_string()) { err = path + "." + key + ": must be strings"; return false; }
        out.push_back(v.get<std::string>());
    }
    return true;
}

nlohmann::json NetworkToJson(const NetworkConfig& n) {
    nlohmann::json j;
    nlohmann::json serial = nlohmann::json::array();
    for (const auto& p : n.serial) serial.push_back(SerialPortToJson(p));
    j["serial"] = std::move(serial);
    nlohmann::json eth = nlohmann::json::array();
    for (const auto& p : n.ethernet) eth.push_back(EtherPortToJson(p));
    j["ethernet"] = std::move(eth);
    j["modbusServerPort"] = n.modbusServerPort;
    j["opcUaServerPort"] = n.opcUaServerPort;
    j["deviceServerPort"] = n.deviceServerPort;
    if (!n.devices.empty()) {
        nlohmann::json devs = nlohmann::json::array();
        for (const auto& d : n.devices) {
            nlohmann::json e = {{"port", d.port}, {"protocol", d.protocol},
                                {"unit", d.unit}};
            if (!d.name.empty()) e["name"] = d.name;
            if (!d.host.empty()) e["host"] = d.host;
            if (d.tcpPort != 0) e["tcpPort"] = d.tcpPort;
            if (d.inByte != 0) e["inByte"] = d.inByte;
            if (d.inCount != 0) e["inCount"] = d.inCount;
            if (d.outByte != 0) e["outByte"] = d.outByte;
            if (d.outCount != 0) e["outCount"] = d.outCount;
            if (d.pollMs != 10) e["pollMs"] = d.pollMs;
            if (d.addr != 0) e["addr"] = d.addr;
            if (d.aux != 0) e["aux"] = d.aux;
            if (!d.enabled) e["enabled"] = false;
            devs.push_back(std::move(e));
        }
        j["devices"] = std::move(devs);
    }
    return j;
}

bool LoadNetwork(const nlohmann::json& nj, NetworkConfig& out, std::string& err) {
    if (!nj.is_object()) { err = "ldproj.network: must be object"; return false; }
    if (nj.contains("serial")) {
        const nlohmann::json& a = nj.at("serial");
        if (!a.is_array()) { err = "ldproj.network.serial: must be array"; return false; }
        out.serial.clear();
        for (size_t i = 0; i < a.size(); ++i) {
            const std::string p = "ldproj.network.serial[" + std::to_string(i) + "]";
            const nlohmann::json& e = a[i];
            if (!e.is_object()) { err = p + ": must be object"; return false; }
            SerialPortConfig s;
            if (!ReadString(e, "id", "COM0", s.id, p, err)) return false;
            if (!ReadString(e, "type", "RS232", s.type, p, err)) return false;
            if (!ReadProtocols(e, "protocols", {}, s.protocols, p, err)) return false;
            if (!ReadInt(e, "baud", 115200, s.baud, p, err)) return false;
            if (!ReadInt(e, "parity", 0, s.parity, p, err)) return false;
            if (!ReadInt(e, "dataBits", 8, s.dataBits, p, err)) return false;
            if (!ReadInt(e, "stopBits", 1, s.stopBits, p, err)) return false;
            if (!ReadInt(e, "unitId", 1, s.unitId, p, err)) return false;
            if (!ReadInt(e, "responseTimeoutMs", 500, s.responseTimeoutMs, p, err)) return false;
            if (!ReadInt(e, "interFrameDelayMs", 10, s.interFrameDelayMs, p, err)) return false;
            out.serial.push_back(std::move(s));
        }
    }
    if (nj.contains("ethernet")) {
        const nlohmann::json& a = nj.at("ethernet");
        if (!a.is_array()) { err = "ldproj.network.ethernet: must be array"; return false; }
        out.ethernet.clear();
        for (size_t i = 0; i < a.size(); ++i) {
            const std::string p = "ldproj.network.ethernet[" + std::to_string(i) + "]";
            const nlohmann::json& e = a[i];
            if (!e.is_object()) { err = p + ": must be object"; return false; }
            EthernetPortConfig s;
            if (!ReadString(e, "id", "ETH_A", s.id, p, err)) return false;
            ReadOptBool(e, "dhcp", s.dhcp);
            if (!ReadString(e, "ip", "192.168.1.100", s.ip, p, err)) return false;
            ReadOptStr(e, "mask", s.mask);
            ReadOptStr(e, "gateway", s.gateway);
            ReadOptStr(e, "peerIp", s.peerIp);
            if (!ReadProtocols(e, "protocols", {}, s.protocols, p, err)) return false;
            if (!ReadInt(e, "tcpPort", 502, s.tcpPort, p, err)) return false;
            if (!ReadInt(e, "unitId", 1, s.unitId, p, err)) return false;
            if (!ReadInt(e, "timeoutMs", 4000, s.timeoutMs, p, err)) return false;
            out.ethernet.push_back(std::move(s));
        }
    }
    // 服务端口缺省取常量值（缺 network 段/缺键的老工程行为完全不变）
    if (!ReadInt(nj, "modbusServerPort", out.modbusServerPort, out.modbusServerPort,
                 "ldproj.network", err))
        return false;
    if (!ReadInt(nj, "opcUaServerPort", out.opcUaServerPort, out.opcUaServerPort,
                 "ldproj.network", err))
        return false;
    if (!ReadInt(nj, "deviceServerPort", out.deviceServerPort, out.deviceServerPort,
                 "ldproj.network", err))
        return false;
    if (nj.contains("devices")) {
        const nlohmann::json& a = nj.at("devices");
        if (!a.is_array()) { err = "ldproj.network.devices: must be array"; return false; }
        out.devices.clear();
        for (size_t i = 0; i < a.size(); ++i) {
            const std::string p = "ldproj.network.devices[" + std::to_string(i) + "]";
            const nlohmann::json& e = a[i];
            if (!e.is_object()) { err = p + ": must be object"; return false; }
            NetworkDevice d;
            if (!ReadString(e, "port", "ETH_A", d.port, p, err)) return false;
            if (!ReadString(e, "protocol", {}, d.protocol, p, err)) return false;
            if (!ReadString(e, "name", {}, d.name, p, err)) return false;
            if (!ReadString(e, "host", {}, d.host, p, err)) return false;
            if (!ReadInt(e, "unit", 0, d.unit, p, err)) return false;
            if (!ReadInt(e, "tcpPort", 0, d.tcpPort, p, err)) return false;
            if (!ReadInt(e, "inByte", 0, d.inByte, p, err)) return false;
            if (!ReadInt(e, "inCount", 0, d.inCount, p, err)) return false;
            if (!ReadInt(e, "outByte", 0, d.outByte, p, err)) return false;
            if (!ReadInt(e, "outCount", 0, d.outCount, p, err)) return false;
            if (!ReadInt(e, "pollMs", 10, d.pollMs, p, err)) return false;
            if (!ReadInt(e, "addr", 0, d.addr, p, err)) return false;
            if (!ReadInt(e, "aux", 0, d.aux, p, err)) return false;
            ReadOptBool(e, "enabled", d.enabled);
            // 组态自洽性：端口必须存在、协议名必须在名单里。装载期就报错，
            // 好过驱动起来才发现连不上一个不存在的端口（省一次现场排查）。
            const NetworkConfig& nc = out;   // out 此时已是完整端口表 + 缺省服务端口
            ResolvedDevice rd;
            if (!nc.ResolveDevice(d, rd, &err)) {
                err = p + ": " + err;
                return false;
            }
            out.devices.push_back(std::move(d));
        }
    }
    return true;
}

// ---- POU 分组（文件夹）路径工具 ----
namespace {
bool IsSpaceCh(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
std::string TrimSpaces(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && IsSpaceCh(s[b])) ++b;
    while (e > b && IsSpaceCh(s[e - 1])) --e;
    return s.substr(b, e - b);
}
}  // namespace

nlohmann::json VarDeclToJson(const VarDecl& v) {
    nlohmann::json j = {{"name", v.name}, {"type", v.type},
                        {"class", v.cls}, {"init", v.init}};
    if (!v.initText.empty()) j["initText"] = v.initText;
    // CODESYS 声明表的扩展列：只在非默认时写，老工程与简单工程保持精简
    if (!v.address.empty())  j["address"] = v.address;
    if (v.retain)            j["retain"] = true;
    if (v.persistent)        j["persistent"] = true;
    if (v.constant)          j["constant"] = true;
    if (!v.access.empty())   j["access"] = v.access;
    if (!v.comment.empty())  j["comment"] = v.comment;
    if (!v.attrs.empty())    j["attrs"] = v.attrs;
    return j;
}


bool LoadVarDecls(const nlohmann::json& arr, std::vector<VarDecl>& out,
                  const std::string& path, std::string& err) {
    if (!arr.is_array()) { err = path + ": must be array"; return false; }
    for (size_t i = 0; i < arr.size(); ++i) {
        const nlohmann::json& e = arr[i];
        const std::string p = path + "[" + std::to_string(i) + "]";
        if (!e.is_object()) { err = p + ": must be object"; return false; }
        VarDecl v;
        if (!ReadString(e, "name", "", v.name, p, err)) return false;
        if (!ReadString(e, "type", "INT", v.type, p, err)) return false;
        if (!ReadString(e, "class", "VAR", v.cls, p, err)) return false;
        if (e.contains("init")) {
            const nlohmann::json& iv = e.at("init");
            if (!iv.is_number()) { err = p + ".init: not a number"; return false; }
            v.init = iv.get<long long>();
        }
        if (e.contains("initText") && e.at("initText").is_string())
            v.initText = e.at("initText").get<std::string>();
        ReadOptStr(e, "address", v.address);
        ReadOptBool(e, "retain", v.retain);
        ReadOptBool(e, "persistent", v.persistent);
        ReadOptBool(e, "constant", v.constant);
        ReadOptStr(e, "access", v.access);
        ReadOptStr(e, "comment", v.comment);
        ReadOptStr(e, "attrs", v.attrs);
        out.push_back(std::move(v));
    }
    return true;
}

// ---- POU 子对象（成员）序列化 ----
nlohmann::json AccessorToJson(const PropertyAccessor& a) {
    nlohmann::json j;
    j["language"] = PouLangName(a.language);
    if (a.language == PouLanguage::St || a.language == PouLanguage::Il)
        j["text"] = a.text;
    if (a.language == PouLanguage::Fbd) j["fbd"] = a.fbd;
    if (a.language == PouLanguage::Sfc) j["sfc"] = a.sfc;
    if (a.language == PouLanguage::Cfc) j["cfc"] = a.cfc;
    if (a.language == PouLanguage::Ld) {
        j["ladder"] = a.ladder;
        j["ir"] = IrToJson(a.ir);
    }
    return j;
}

bool LoadAccessor(const nlohmann::json& e, PropertyAccessor& out,
                  const std::string& path, std::string& err) {
    if (!e.is_object()) { err = path + ": must be object"; return false; }
    out.present = true;
    std::string lang;
    if (!ReadString(e, "language", "st", lang, path, err)) return false;
    if (!PouLangFromName(lang, out.language)) {
        err = path + ".language: unknown \"" + lang + "\"";
        return false;
    }
    if (out.language == PouLanguage::St || out.language == PouLanguage::Il) {
        if (!ReadString(e, "text", "", out.text, path, err)) return false;
    } else if (out.language == PouLanguage::Fbd) {
        if (e.contains("fbd")) {
            if (!e.at("fbd").is_object()) { err = path + ".fbd: must be object"; return false; }
            out.fbd = e.at("fbd");
        }
    } else if (out.language == PouLanguage::Sfc) {
        if (e.contains("sfc")) {
            if (!e.at("sfc").is_object()) { err = path + ".sfc: must be object"; return false; }
            out.sfc = e.at("sfc");
        }
    } else if (out.language == PouLanguage::Cfc) {
        if (e.contains("cfc")) {
            if (!e.at("cfc").is_object()) { err = path + ".cfc: must be object"; return false; }
            out.cfc = e.at("cfc");
        }
    } else if (out.language == PouLanguage::Ld) {
        if (e.contains("ladder")) {
            if (!e.at("ladder").is_object()) {
                err = path + ".ladder: must be object";
                return false;
            }
            out.ladder = e.at("ladder");
        }
        if (e.contains("ir") && !IrFromJson(e.at("ir"), out.ir, err)) {
            err = path + ".ir: " + err;
            return false;
        }
    }
    return true;
}

nlohmann::json MemberToJson(const PouMemberDoc& m) {
    nlohmann::json j;
    j["name"] = m.name;
    j["kind"] = PouMemberKindName(m.kind);
    j["language"] = PouLangName(m.language);
    if (m.language == PouLanguage::St || m.language == PouLanguage::Il)
        j["text"] = m.text;
    if (m.language == PouLanguage::Fbd) j["fbd"] = m.fbd;
    if (m.language == PouLanguage::Sfc) j["sfc"] = m.sfc;
    if (m.language == PouLanguage::Cfc) j["cfc"] = m.cfc;
    if (m.language == PouLanguage::Ld) {
        j["ladder"] = m.ladder;
        j["ir"] = IrToJson(m.ir);
    }
    // 方法：非 ST 形参表 / 返回类型 / 标记（缺省不写）
    if (m.kind == PouMemberKind::Method) {
        if (m.language != PouLanguage::St) {
            nlohmann::json vars = nlohmann::json::array();
            for (const auto& v : m.vars) vars.push_back(VarDeclToJson(v));
            j["vars"] = std::move(vars);
        }
        if (!m.returnType.empty()) j["returnType"] = m.returnType;
        if (m.isAbstract) j["abstract"] = true;
        if (m.isFinal)    j["final"] = true;
        if (m.isOverride) j["override"] = true;
    }
    // 属性：类型 + 存在的访问器
    if (m.kind == PouMemberKind::Property) {
        j["propertyType"] = m.propType;
        if (m.getter.present) j["get"] = AccessorToJson(m.getter);
        if (m.setter.present) j["set"] = AccessorToJson(m.setter);
    }
    return j;
}

bool LoadMember(const nlohmann::json& e, PouMemberDoc& out,
                const std::string& path, std::string& err) {
    if (!e.is_object()) { err = path + ": must be object"; return false; }
    if (!ReadString(e, "name", "", out.name, path, err)) return false;
    if (out.name.empty()) { err = path + ".name: empty"; return false; }
    std::string kind;
    if (!ReadString(e, "kind", "action", kind, path, err)) return false;
    if (!PouMemberKindFromName(kind, out.kind)) {
        err = path + ".kind: unknown \"" + kind + "\"";
        return false;
    }
    std::string lang;
    if (!ReadString(e, "language", "st", lang, path, err)) return false;
    if (!PouLangFromName(lang, out.language)) {
        err = path + ".language: unknown \"" + lang + "\"";
        return false;
    }
    if (out.language == PouLanguage::St || out.language == PouLanguage::Il) {
        if (!ReadString(e, "text", "", out.text, path, err)) return false;
    } else if (out.language == PouLanguage::Fbd) {
        if (e.contains("fbd")) {
            if (!e.at("fbd").is_object()) { err = path + ".fbd: must be object"; return false; }
            out.fbd = e.at("fbd");
        }
    } else if (out.language == PouLanguage::Sfc) {
        if (e.contains("sfc")) {
            if (!e.at("sfc").is_object()) { err = path + ".sfc: must be object"; return false; }
            out.sfc = e.at("sfc");
        }
    } else if (out.language == PouLanguage::Cfc) {
        if (e.contains("cfc")) {
            if (!e.at("cfc").is_object()) { err = path + ".cfc: must be object"; return false; }
            out.cfc = e.at("cfc");
        }
    } else if (out.language == PouLanguage::Ld) {
        if (e.contains("ladder")) {
            if (!e.at("ladder").is_object()) {
                err = path + ".ladder: must be object";
                return false;
            }
            out.ladder = e.at("ladder");
        }
        if (e.contains("ir") && !IrFromJson(e.at("ir"), out.ir, err)) {
            err = path + ".ir: " + err;
            return false;
        }
    }
    if (out.kind == PouMemberKind::Method) {
        if (e.contains("vars") &&
            !LoadVarDecls(e.at("vars"), out.vars, path + ".vars", err))
            return false;
        ReadOptStr(e, "returnType", out.returnType);
        ReadOptBool(e, "abstract", out.isAbstract);
        ReadOptBool(e, "final", out.isFinal);
        ReadOptBool(e, "override", out.isOverride);
    }
    if (out.kind == PouMemberKind::Property) {
        ReadOptStr(e, "propertyType", out.propType);
        if (e.contains("get") &&
            !LoadAccessor(e.at("get"), out.getter, path + ".get", err))
            return false;
        if (e.contains("set") &&
            !LoadAccessor(e.at("set"), out.setter, path + ".set", err))
            return false;
    }
    return true;
}

nlohmann::json PouToJson(const PouDoc& p) {
    nlohmann::json j;
    j["name"] = p.name;
    j["kind"] = PouKindName(p.kind);
    j["language"] = PouLangName(p.language);
    // 分组只在非根时写：老工程与工具看到的字节不变（缺字段 = 根目录）
    if (!p.group.empty()) j["group"] = p.group;
    nlohmann::json vars = nlohmann::json::array();
    for (const auto& v : p.vars) vars.push_back(VarDeclToJson(v));
    j["vars"] = std::move(vars);
    if (p.language == PouLanguage::St || p.language == PouLanguage::Il)
        j["text"] = p.text;
    if (p.language == PouLanguage::Fbd) j["fbd"] = p.fbd;
    if (p.language == PouLanguage::Sfc) j["sfc"] = p.sfc;
    if (p.language == PouLanguage::Cfc) j["cfc"] = p.cfc;
    if (p.language == PouLanguage::Ld) {
        j["ladder"] = p.ladder;
        j["ir"] = IrToJson(p.ir);
    }
    if (p.language == PouLanguage::Ir) j["ir"] = IrToJson(p.ir);
    // POU 子对象：非空才写（无子对象工程字节不变）
    if (!p.members.empty()) {
        nlohmann::json members = nlohmann::json::array();
        for (const auto& m : p.members) members.push_back(MemberToJson(m));
        j["members"] = std::move(members);
    }
    return j;
}

bool LoadPou(const nlohmann::json& e, PouDoc& out, const std::string& path,
             std::string& err) {
    if (!e.is_object()) { err = path + ": must be object"; return false; }
    if (!ReadString(e, "name", "", out.name, path, err)) return false;
    if (out.name.empty()) { err = path + ".name: empty"; return false; }
    std::string kind, lang;
    if (!ReadString(e, "kind", "PROGRAM", kind, path, err)) return false;
    if (!PouKindFromName(kind, out.kind)) {
        err = path + ".kind: unknown \"" + kind + "\"";
        return false;
    }
    if (!ReadString(e, "language", "st", lang, path, err)) return false;
    if (!PouLangFromName(lang, out.language)) {
        err = path + ".language: unknown \"" + lang + "\"";
        return false;
    }
    // INTERFACE 是纯声明（只有方法签名，没有体、没有图形表示），语言固定为 ST：
    // 工程文件里写了别的语言也归一到 ST，免得下游按 language 分派时走进
    // "非 ST 的 FB/FUNCTION" 那条路（那条路假定有体可编，接口没有）。
    if (out.kind == PouKind::Interface) out.language = PouLanguage::St;
    // 分组路径（可选；缺省 = 根目录）。格式不合法就拒：坏路径会让树渲染出
    // 半个不存在的层级，比直接报错难查得多。
    if (e.contains("group")) {
        if (!e.at("group").is_string()) { err = path + ".group: must be string"; return false; }
        std::string group = e.at("group").get<std::string>();
        std::string why;
        if (!GroupPathValid(group, &why)) {
            err = path + ".group: 非法分组路径 \"" + group + "\"：" + why;
            return false;
        }
        out.group = std::move(group);
    }
    if (e.contains("vars") &&
        !LoadVarDecls(e.at("vars"), out.vars, path + ".vars", err))
        return false;
    if (out.language == PouLanguage::St || out.language == PouLanguage::Il) {
        if (!ReadString(e, "text", "", out.text, path, err)) return false;
    } else if (out.language == PouLanguage::Fbd) {
        if (e.contains("fbd") && !e.at("fbd").is_object()) {
            err = path + ".fbd: must be object";
            return false;
        }
        if (e.contains("fbd")) out.fbd = e.at("fbd");
    } else if (out.language == PouLanguage::Sfc) {
        if (e.contains("sfc") && !e.at("sfc").is_object()) {
            err = path + ".sfc: must be object";
            return false;
        }
        if (e.contains("sfc")) out.sfc = e.at("sfc");
    } else if (out.language == PouLanguage::Cfc) {
        // CFC 体：与 FBD/SFC 同一形态（图 JSON 原样存，编译期再解析），
        // 结构合法性由 CfcFromJson 在使用点校验 —— 存档侧不重复把关。
        if (e.contains("cfc") && !e.at("cfc").is_object()) {
            err = path + ".cfc: must be object";
            return false;
        }
        if (e.contains("cfc")) out.cfc = e.at("cfc");
    } else if (out.language == PouLanguage::Ld) {
        if (e.contains("ladder")) {
            if (!e.at("ladder").is_object()) {
                err = path + ".ladder: must be object";
                return false;
            }
            out.ladder = e.at("ladder");
        }
        if (e.contains("ir") && !IrFromJson(e.at("ir"), out.ir, err)) {
            err = path + ".ir: " + err;
            return false;
        }
    } else if (out.language == PouLanguage::Ir) {
        // IR 级库 POU：只有编译产物（无 text/fbd/sfc/ladder 源码段可读）
        if (e.contains("ir") && !IrFromJson(e.at("ir"), out.ir, err)) {
            err = path + ".ir: " + err;
            return false;
        }
    }
    // POU 子对象（可选；缺省 = 无子对象）
    if (e.contains("members")) {
        if (!e.at("members").is_array()) { err = path + ".members: must be array"; return false; }
        const nlohmann::json& arr = e.at("members");
        for (size_t i = 0; i < arr.size(); ++i) {
            PouMemberDoc m;
            const std::string mp = path + ".members[" + std::to_string(i) + "]";
            if (!LoadMember(arr[i], m, mp, err)) return false;
            out.members.push_back(std::move(m));
        }
    }
    return true;
}

bool LoadTasks(const nlohmann::json& arr, std::vector<TaskConfig>& out,
               const std::string& path, std::string& err) {
    if (!arr.is_array()) { err = path + ": must be array"; return false; }
    for (size_t i = 0; i < arr.size(); ++i) {
        const nlohmann::json& e = arr[i];
        const std::string p = path + "[" + std::to_string(i) + "]";
        if (!e.is_object()) { err = p + ": must be object"; return false; }
        TaskConfig t;
        if (!ReadString(e, "name", "MainTask", t.name, p, err)) return false;
        if (!ReadInt(e, "intervalUs", 0, t.intervalUs, p, err)) return false;
        if (!ReadInt(e, "priority", 0, t.priority, p, err)) return false;
        if (t.priority < 0 || t.priority > 31) {
            err = p + ".priority: 任务优先级必须在 0..31 之间（当前 " +
                  std::to_string(t.priority) + "）";
            return false;
        }
        if (!ReadInt(e, "watchdogUs", 0, t.watchdogUs, p, err)) return false;
        // 任务类型：新字段 type 优先；旧工程只有 single（true = 外部事件任务）。
        // 未知类型名**点名报错**，不落默认 —— 读成 Cyclic 会让一个事件任务
        // 每拍狂跑，比装载失败难查得多。
        if (e.contains("type")) {
            if (!e.at("type").is_string()) {
                err = p + ".type: must be string"; return false;
            }
            if (!TaskTypeFromName(e.at("type").get<std::string>(), t.type)) {
                err = p + ".type: 未知任务类型 '" + e.at("type").get<std::string>() +
                      "'（可用 cyclic/freewheeling/event/external/status）";
                return false;
            }
        } else {
            // single 缺省 false（旧工程没有这项）；真值只能是 true
            if (e.contains("single") && !e.at("single").is_boolean()) {
                err = p + ".single: must be bool"; return false;
            }
            if (e.value("single", false)) t.type = TaskType::ExternalEvent;
        }
        if (!ReadString(e, "eventVar", "", t.eventVar, p, err)) return false;
        if (e.contains("watchdogEnable")) {
            if (!e.at("watchdogEnable").is_boolean()) {
                err = p + ".watchdogEnable: must be bool"; return false;
            }
            t.watchdogEnable = e.at("watchdogEnable").get<bool>();
        }
        if (e.contains("autoStart")) {
            if (!e.at("autoStart").is_boolean()) {
                err = p + ".autoStart: must be bool"; return false;
            }
            t.autoStart = e.at("autoStart").get<bool>();
        }
        if (!ReadInt(e, "watchdogSensitivity", 1, t.watchdogSensitivity, p, err))
            return false;
        if (t.watchdogSensitivity < 1) {
            err = p + ".watchdogSensitivity: 必须 >= 1"; return false;
        }
        // 事件任务没填触发变量：**装载期放行**，由运行期告警一次（"该任务不会激活"）。
        // 这里不报错是有意的 —— 编辑器的页签模式是即时回写的，用户刚把类型切成"事件"
        // 还没填变量时工程里就短暂是这个状态；装载期报错会让存过盘的工程**打不开**，
        // 而用户本来只需要在对话框里补一个变量名。
        if (e.contains("pous")) {
            const nlohmann::json& ps = e.at("pous");
            if (!ps.is_array()) { err = p + ".pous: must be array"; return false; }
            for (const auto& n : ps) {
                if (!n.is_string()) { err = p + ".pous: must be strings"; return false; }
                t.pous.push_back(n.get<std::string>());
            }
        }
        out.push_back(std::move(t));
    }
    return true;
}

// ---- format 2 兼容导入：st 文本数组 -> ST POU ----
void ImportV2St(const nlohmann::json& stArr, std::vector<PouDoc>& out) {
    for (const auto& e : stArr) {
        if (!e.is_object()) continue;
        PouDoc p;
        p.kind = PouKind::Program;
        p.language = PouLanguage::St;
        p.name = e.value("name", "MAIN");
        p.text = e.value("source", "");
        out.push_back(std::move(p));
    }
}

// 旧版顶层 ladder/ir -> 合成首个 "Main" LD POU（v2/v3 旧文件兼容）。
// 旧执行语义 = 梯形图先于任务内 POU：故 POU 插到首位，且并入首个任务最前。
void MigrateLegacyLadder(ProjectDoc& out) {
    for (const auto& p : out.pous)
        if (p.language == PouLanguage::Ld)
            return;  // 已是新版结构（含 LD POU），忽略顶层遗留字段
    if (!out.ladder.is_object() || out.ladder.empty())
        return;  // 无梯形图体（纯 ST/FBD/SFC 工程或空工程）

    std::string name = "Main";
    for (int i = 1; out.FindPou(name) != nullptr; ++i)
        name = "Main" + std::to_string(i);

    PouDoc p;
    p.name = name;
    p.kind = PouKind::Program;
    p.language = PouLanguage::Ld;
    p.ladder = out.ladder;
    p.ir = out.ir;
    out.pous.insert(out.pous.begin(), std::move(p));
    if (!out.tasks.empty())
        out.tasks.front().pous.insert(out.tasks.front().pous.begin(), name);
}

} // namespace

// ---- POU 分组（文件夹）路径工具 ----
// 注意放在匿名 namespace 之外：这些是头文件里对外声明的接口，放进去会与
// ladderapp:: 的声明撞成"调用不明确"（同一个名字既有外部链接又有内部链接）。
std::vector<std::string> SplitGroupPath(const std::string& path) {
    std::vector<std::string> parts;
    size_t i = 0;
    for (;;) {
        const size_t slash = path.find('/', i);
        const size_t end = slash == std::string::npos ? path.size() : slash;
        if (end > i) parts.push_back(path.substr(i, end - i));
        if (slash == std::string::npos) break;
        i = slash + 1;
    }
    return parts;
}

std::string JoinGroupPath(const std::vector<std::string>& parts) {
    std::string out;
    for (const std::string& seg : parts) {
        if (seg.empty()) continue;
        if (!out.empty()) out += '/';
        out += seg;
    }
    return out;
}

bool GroupPathValid(const std::string& path, std::string* why) {
    auto fail = [why](const std::string& m) {
        if (why != nullptr) *why = m;
        return false;
    };
    if (path.empty()) return true;   // 根目录
    if (path.front() == '/') return fail("不能以 '/' 开头");
    if (path.back() == '/') return fail("不能以 '/' 结尾");
    if (path.find("//") != std::string::npos) return fail("有空段（'//'）");
    for (const std::string& seg : SplitGroupPath(path)) {
        // 首尾空白会让树上的名字与"移动到分组"菜单项对不上，直接不许
        if (seg != TrimSpaces(seg)) return fail("分组名首尾不能有空白");
        if (seg.size() > 64) return fail("单段名长度不得超过 64");
        for (unsigned char c : seg) {
            if (c < 0x20) return fail("分组名不能含控制字符");
            if (c == '\\') return fail("分组名不能含反斜杠");
        }
    }
    return true;
}

void EnsureFolderPath(std::vector<std::string>& folders, const std::string& path) {
    std::vector<std::string> acc;
    for (const std::string& seg : SplitGroupPath(path)) {
        acc.push_back(seg);
        const std::string p = JoinGroupPath(acc);
        if (std::find(folders.begin(), folders.end(), p) == folders.end())
            folders.push_back(p);
    }
}

std::vector<std::string> AllFolderPaths(const ProjectDoc& doc) {
    std::vector<std::string> folders;
    for (const std::string& f : doc.pouFolders) EnsureFolderPath(folders, f);
    for (const auto& p : doc.pous) EnsureFolderPath(folders, p.group);
    return folders;
}

// ---- 从站类别与站号重编（网络组态拓扑视图的公共口径）----
const char* EcatKindLabel(const std::string& kind) {
    if (kind == "coupler") return "耦合器";
    if (kind == "di") return "数字量输入";
    if (kind == "do") return "数字量输出";
    if (kind == "io") return "数字量 IO";
    if (kind == "ai") return "模拟量输入";
    if (kind == "ao") return "模拟量输出";
    if (kind == "drive") return "驱动/轴";
    return "其他";
}

bool IsEcatKindName(const std::string& kind) {
    return kind == "coupler" || kind == "di" || kind == "do" || kind == "io" ||
           kind == "ai" || kind == "ao" || kind == "drive" || kind == "other";
}

// 型号 → 类别（内置目录条目与老工程记录都不带 kind，落库前统一推断一次）。
// 规则按 EtherCAT 常见厂牌：EK*/BK* 耦合器、EL1/2/3/4xxx 数字量/模拟量、
// 伺服/驱动（含虚拟驱动）按名字里出现的关键词认。
const char* InferEcatKind(const std::string& type, const std::string& name) {
    std::string t = type;
    for (auto& c : t) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    std::string n = name;
    for (auto& c : n) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (t.rfind("EK", 0) == 0 || t.rfind("BK", 0) == 0) return "coupler";
    if (t.rfind("EL1", 0) == 0) return "di";
    if (t.rfind("EL2", 0) == 0) return "do";
    if (t.rfind("EL3", 0) == 0) return "ai";
    if (t.rfind("EL4", 0) == 0) return "ao";
    // 伺服/驱动：常见厂牌型号（IS620N/SV660N/GR10…）与虚拟驱动
    if (n.find("SERVO") != std::string::npos || n.find("DRIVE") != std::string::npos ||
        n.find("AXIS") != std::string::npos || t.rfind("SV", 0) == 0 ||
        t.rfind("IS6", 0) == 0)
        return "drive";
    return "other";
}

const char* EcatKindOf(const EsiDeviceRef& s) {
    if (!s.kind.empty() && IsEcatKindName(s.kind)) return s.kind.c_str();
    return InferEcatKind(s.type, s.name);
}

void RenumberEtherCatSlaves(EtherCatConfig& ec) {
    for (size_t i = 0; i < ec.esiDevices.size(); ++i) {
        ec.esiDevices[i].slave = static_cast<int>(i) + 1;
        if (ec.esiDevices[i].kind.empty()) {
            ec.esiDevices[i].kind = EcatKindOf(ec.esiDevices[i]);
        }
    }
}

// ---- EtherCatConfig 装载期校验（轴缩放 / 轴组 / 凸轮表）----
bool ValidateEtherCatConfig(const EtherCatConfig& ec, std::string& err) {
    auto fail = [&](const std::string& m) { err = m; return false; };
    // 轴名全局唯一（它们是 AXIS_REF 全局实例名），缩放必须为正
    std::set<std::string> usedNames;
    for (size_t i = 0; i < ec.axes.size(); ++i) {
        const AxisConfig& a = ec.axes[i];
        const std::string p = "ethercat.axes[" + std::to_string(i) + "]";
        if (a.name.empty()) return fail(p + ": 轴名不能为空");
        if (!usedNames.insert(a.name).second)
            return fail(p + ": 轴名 '" + a.name + "' 重复（轴名必须全局唯一）");
        if (a.countsPerUnitNum <= 0 || a.countsPerUnitDen <= 0)
            return fail(p + ": 轴 '" + a.name +
                        "' 的 countsPerUnitNum/countsPerUnitDen 必须都为正数（收到 " +
                        std::to_string(a.countsPerUnitNum) + "/" +
                        std::to_string(a.countsPerUnitDen) + "）");
    }
    // 轴组：名字与轴/其他组/凸轮表不重，成员 1..8、轴号在范围内且不重复
    for (size_t i = 0; i < ec.groups.size(); ++i) {
        const AxisGroupConfig& g = ec.groups[i];
        const std::string p = "ethercat.groups[" + std::to_string(i) + "]";
        if (g.name.empty()) return fail(p + ": 轴组名不能为空");
        if (!usedNames.insert(g.name).second)
            return fail(p + ": 名字 '" + g.name + "' 与轴/其他轴组/凸轮表重名");
        if (g.axes.empty() || g.axes.size() > 8)
            return fail(p + ": 轴组 '" + g.name + "' 成员数必须在 1..8 之间（收到 " +
                        std::to_string(g.axes.size()) + "）");
        std::set<int> seenAxes;
        for (int id : g.axes) {
            if (id < 0 || static_cast<size_t>(id) >= ec.axes.size())
                return fail(p + ": 轴组成员轴号 " + std::to_string(id) +
                            " 超出已配置轴范围 0.." +
                            std::to_string(static_cast<int>(ec.axes.size()) - 1));
            if (!seenAxes.insert(id).second)
                return fail(p + ": 轴组 '" + g.name + "' 中轴号 " +
                            std::to_string(id) + " 重复");
        }
    }
    // 凸轮表：名字不重、>=2 点、有限值、主轴严格单调
    for (size_t i = 0; i < ec.camTables.size(); ++i) {
        const CamTableConfig& t = ec.camTables[i];
        const std::string p = "ethercat.camTables[" + std::to_string(i) + "]";
        if (t.name.empty()) return fail(p + ": 凸轮表名不能为空");
        if (!usedNames.insert(t.name).second)
            return fail(p + ": 名字 '" + t.name + "' 与轴/轴组/其他凸轮表重名");
        if (t.points.size() < 2)
            return fail(p + ": 凸轮表 '" + t.name + "' 至少需要 2 个点（收到 " +
                        std::to_string(t.points.size()) + "）");
        for (size_t k = 0; k < t.points.size(); ++k) {
            const CamPoint& q = t.points[k];
            if (!std::isfinite(q.master) || !std::isfinite(q.slave))
                return fail(p + ".points[" + std::to_string(k) + "]: 主/从位置必须是有限数");
            if (k > 0 && !(q.master > t.points[k - 1].master))
                return fail(p + ": 主轴位置必须严格单调递增（点 " +
                            std::to_string(k - 1) + "=" +
                            std::to_string(t.points[k - 1].master) + "、点 " +
                            std::to_string(k) + "=" + std::to_string(q.master) + "）");
        }
    }
    return true;
}

// 映像字节 → 从站字节。空表按直线 1:1；写了表就以表为准，没覆盖到的字节是"未绑定"
//（读作 0、写丢弃）—— 猜一个默认从站会把输出打到别的设备上，比不绑更糟。
bool IoConfig::Resolve(bool input, int imageByte, int* slave, int* slaveByte) const {
    if (imageByte < 0 || slave == nullptr || slaveByte == nullptr) return false;
    for (const auto& e : map) {
        if (e.input != input) continue;
        if (imageByte >= e.imageByte && imageByte < e.imageByte + e.count) {
            *slave = e.slave;
            *slaveByte = e.slaveByte + (imageByte - e.imageByte);
            return true;
        }
    }
    if (!map.empty()) return false;
    *slave = 0;
    *slaveByte = imageByte;
    return true;
}

const char* PouKindName(PouKind k) {
    switch (k) {
    case PouKind::Program: return "PROGRAM";
    case PouKind::FunctionBlock: return "FUNCTION_BLOCK";
    case PouKind::Function: return "FUNCTION";
    case PouKind::Interface: return "INTERFACE";
    }
    return "PROGRAM";
}

bool PouKindFromName(const std::string& s, PouKind& out) {
    std::string u;
    u.reserve(s.size());
    for (char c : s) u.push_back(static_cast<char>(toupper(static_cast<unsigned char>(c))));
    if (u == "PROGRAM") { out = PouKind::Program; return true; }
    if (u == "FUNCTION_BLOCK") { out = PouKind::FunctionBlock; return true; }
    if (u == "FUNCTION") { out = PouKind::Function; return true; }
    if (u == "INTERFACE") { out = PouKind::Interface; return true; }
    return false;
}

const char* PouMemberKindName(PouMemberKind k) {
    switch (k) {
    case PouMemberKind::Action:     return "action";
    case PouMemberKind::Method:     return "method";
    case PouMemberKind::Property:   return "property";
    case PouMemberKind::Transition: return "transition";
    }
    return "action";
}

bool PouMemberKindFromName(const std::string& s, PouMemberKind& out) {
    std::string u;
    u.reserve(s.size());
    for (char c : s) u.push_back(static_cast<char>(tolower(static_cast<unsigned char>(c))));
    if (u == "action")     { out = PouMemberKind::Action;     return true; }
    if (u == "method")     { out = PouMemberKind::Method;     return true; }
    if (u == "property")   { out = PouMemberKind::Property;   return true; }
    if (u == "transition") { out = PouMemberKind::Transition; return true; }
    return false;
}

std::string FlatMemberName(const std::string& owner, const std::string& member) {
    return owner + "_" + member;
}

const PouMemberDoc* FindMember(const PouDoc& pou, const std::string& name) {
    for (const auto& m : pou.members)
        if (m.name == name) return &m;
    return nullptr;
}

PouMemberDoc* FindMember(PouDoc& pou, const std::string& name) {
    for (auto& m : pou.members)
        if (m.name == name) return &m;
    return nullptr;
}

std::string AccessorFlatName(const std::string& owner, const std::string& prop,
                             const std::string& accessor) {
    return FlatMemberName(FlatMemberName(owner, prop), accessor);
}

namespace {

// 把成员实现体按语言搬进合成 POU。
void CopyMemberBody(PouDoc& dst, const std::string& text,
                    const nlohmann::json& fbd, const nlohmann::json& sfc,
                    const nlohmann::json& ladder, const IrProgram& ir) {
    switch (dst.language) {
    case PouLanguage::St:
    case PouLanguage::Il:
        dst.text = text;
        break;
    case PouLanguage::Fbd:
        dst.fbd = fbd;
        break;
    case PouLanguage::Sfc:
        dst.sfc = sfc;
        break;
    case PouLanguage::Ld:
        dst.ladder = ladder;
        dst.ir = ir;
        break;
    case PouLanguage::Ir:
        dst.ir = ir;
        break;
    }
}

void CopyAccessorBody(PouDoc& dst, const PropertyAccessor& a) {
    dst.language = a.language;
    switch (a.language) {
    case PouLanguage::St:
    case PouLanguage::Il:
        dst.text = a.text;
        break;
    case PouLanguage::Fbd:
        dst.fbd = a.fbd;
        break;
    case PouLanguage::Sfc:
        dst.sfc = a.sfc;
        break;
    case PouLanguage::Cfc:
        // 子对象（动作/方法/访问器）用 CFC：体的**存档段**在 P9 才随
        // AccessorToJson/MemberToJson 一起补（对侧 CFC 可作五种宿主的语言，
        // [CE]CFC*EditorFactory 那五对工厂就是这件事）。这里先把体拷过去，
        // 补存档时不会再动这一处。
        dst.cfc = a.cfc;
        break;
    case PouLanguage::Ld:
        dst.ladder = a.ladder;
        dst.ir = a.ir;
        break;
    case PouLanguage::Ir:
        dst.ir = a.ir;
        break;
    }
}

} // namespace

MemberSynthesis SynthesizeMemberPous(const ProjectDoc& doc) {
    MemberSynthesis out;
    // 展平名占用表：按小写折叠判重，先放全部顶层 POU 名，成员展平名撞它们就是冲突
    std::set<std::string> usedFlats;
    for (const auto& p : doc.pous) usedFlats.insert(LowerAscii(p.name));

    for (const auto& ownerPou : doc.pous) {
        // FUNCTION 不可携带子对象（UI 也不给入口）；INTERFACE 只有方法签名，
        // 更不可能挂动作/属性/转移 —— 它的"方法"就是接口方法本身（写在源文本里）。
        if (ownerPou.kind == PouKind::Function || ownerPou.kind == PouKind::Interface)
            continue;
        const bool isPrg = ownerPou.kind == PouKind::Program;

        std::set<std::string> memberSeen;
        for (const auto& m : ownerPou.members) {
            if (!memberSeen.insert(LowerAscii(m.name)).second)
                out.errors.push_back("POU '" + ownerPou.name + "' 的成员名 '" +
                                     m.name + "' 重复");

            // 构造一条合成条目并登记展平名；冲突仍保留条目（便于诊断定位），
            // 但错误必须点名。
            const auto make = [&](const std::string& flat,
                                  const std::string& accessor,
                                  PouLanguage lang,
                                  const std::string& retType,
                                  bool declOnly) {
                if (!usedFlats.insert(LowerAscii(flat)).second)
                    out.errors.push_back(
                        "成员展平名 '" + flat + "' 与现有 POU 或其它成员冲突");
                SyntheticPou sp;
                sp.owner = ownerPou.name;
                sp.member = m.name;
                sp.accessor = accessor;
                sp.memberKind = m.kind;
                sp.programOwner = isPrg;
                sp.declarationOnly = declOnly;
                sp.returnType = retType;
                sp.pou.name = flat;
                sp.pou.kind = PouKind::Function;
                sp.pou.language = lang;
                out.items.push_back(std::move(sp));
                return &out.items.back();
            };

            switch (m.kind) {
            case PouMemberKind::Action: {
                // 动作：无参、无返回值、共享宿主全部变量
                SyntheticPou* sp = make(FlatMemberName(ownerPou.name, m.name),
                                        "", m.language, "", false);
                CopyMemberBody(sp->pou, m.text, m.fbd, m.sfc, m.ladder, m.ir);
                break;
            }
            case PouMemberKind::Method: {
                // 方法：形参来自 m.vars（各语言统一），返回类型/抽象标记来自模型
                SyntheticPou* sp = make(FlatMemberName(ownerPou.name, m.name),
                                        "", m.language, m.returnType,
                                        m.isAbstract);
                sp->pou.vars = m.vars;
                // 非 ST 体的返回槽需显式进变量表（IL/FBD 编译器靠声明表判名）：
                // ST 路径由 FUNCTION 头隐式声明，不注入（否则重复声明）
                if (!m.isAbstract && m.language != PouLanguage::St &&
                    !m.returnType.empty()) {
                    VarDecl r;
                    r.name = m.name;
                    r.type = m.returnType;
                    r.cls.clear();   // 隐式返回槽标记（VarDecl 默认 "VAR"，必须显式清）
                    sp->pou.vars.push_back(r);
                }
                if (!m.isAbstract)
                    CopyMemberBody(sp->pou, m.text, m.fbd, m.sfc, m.ladder,
                                   m.ir);
                break;
            }
            case PouMemberKind::Transition: {
                // 转移：BOOL 条件体（SfcCompiler 按名引用）
                SyntheticPou* sp = make(FlatMemberName(ownerPou.name, m.name),
                                        "", m.language, "BOOL", false);
                if (m.language != PouLanguage::St) {
                    VarDecl r;
                    r.name = m.name;
                    r.type = "BOOL";
                    r.cls.clear();   // 隐式返回槽标记
                    sp->pou.vars.push_back(r);
                }
                CopyMemberBody(sp->pou, m.text, m.fbd, m.sfc, m.ladder, m.ir);
                break;
            }
            case PouMemberKind::Property: {
                // 属性：合成 Get（返回属性类型）/ Set（单输入 Value）两入口
                if (m.getter.present) {
                    const std::string flat =
                        AccessorFlatName(ownerPou.name, m.name, "Get");
                    SyntheticPou* sp = make(flat, "Get", m.getter.language,
                                            m.propType, false);
                    if (m.getter.language != PouLanguage::St) {
                        VarDecl r;
                        r.name = m.name;
                        r.type = m.propType;
                        r.cls.clear();   // 隐式返回槽标记
                        sp->pou.vars.push_back(r);
                    }
                    CopyAccessorBody(sp->pou, m.getter);
                }
                if (m.setter.present) {
                    const std::string flat =
                        AccessorFlatName(ownerPou.name, m.name, "Set");
                    SyntheticPou* sp = make(flat, "Set", m.setter.language,
                                            "", false);
                    VarDecl value;
                    value.name = "Value";
                    value.type = m.propType;
                    value.cls = "INPUT";
                    sp->pou.vars.push_back(std::move(value));
                    CopyAccessorBody(sp->pou, m.setter);
                }
                if (!m.getter.present && !m.setter.present)
                    out.errors.push_back(
                        "属性 '" + FlatMemberName(ownerPou.name, m.name) +
                        "' 必须至少有一个访问器（Get 或 Set）");
                break;
            }
            }
        }
    }
    return out;
}

void PrependOwnerInitBlock(std::vector<IrOp>& body, const std::string& owner,
                           const std::vector<VarDecl>& ownerVars) {
    auto upperTrim = [](const std::string& s) {
        std::string out;
        for (unsigned char ch : s) {
            if (!std::isspace(ch))
                out.push_back(static_cast<char>(std::toupper(ch)));
        }
        return out;
    };
    auto isSkippedDecl = [&](const VarDecl& v) {
        if (v.name.empty() || v.retain || v.persistent) return true;
        const std::string cls = upperTrim(v.cls);
        return cls == "VAR_INPUT" || cls == "INPUT" ||
               cls == "VAR_IN_OUT" || cls == "IN_OUT" ||
               cls == "VAR_EXTERNAL" || cls == "EXTERNAL";
    };

    std::vector<const VarDecl*> inits;
    for (const auto& v : ownerVars) {
        if (isSkippedDecl(v)) continue;
        if (v.init != 0 || !v.initText.empty())
            inits.push_back(&v);
    }
    if (inits.empty()) return;

    const std::string flag = "__self_st_init_" + owner;
    std::vector<IrOp> block;
    // 守卫本身是一个 IF 组：真（未初始化）→ 顺序执行体；假（已初始化）→
    // IfFalse 扫描到配对 END_IF 后跳过。**必须补末尾 END_IF**，否则假扫描找不
    // 到配对、一路冲至段尾，把后续语句全部跳过。
    IrOp j;
    j.op = 51;
    j.name1 = flag;
    block.push_back(j);
    for (const VarDecl* v : inits) {
        const std::string ty = upperTrim(v->type);
        IrOp s;
        s.name1 = "__self_" + v->name;
        if (ty == "REAL" || ty == "LREAL") {
            double dv = static_cast<double>(v->init);
            if (!v->initText.empty()) {
                char* endp = nullptr;
                const double parsed = std::strtod(v->initText.c_str(), &endp);
                if (endp != v->initText.c_str()) dv = parsed;
            }
            s.op = ir::OP_SET_VAR_TO_REAL;
            s.literal = IrValue::FromReal(dv);
        } else if (ty.rfind("STRING", 0) == 0 || ty.rfind("WSTRING", 0) == 0 ||
                   ty == "CHAR" || ty == "WCHAR") {
            const bool wide = !ty.empty() && ty[0] == 'W';
            long long cap = (ty == "CHAR" || ty == "WCHAR") ? 1 : 0;
            const size_t lb = ty.find_first_of("[(");
            if (lb != std::string::npos) {
                const size_t rb = ty.find_first_of("])", lb + 1);
                if (rb != std::string::npos && rb > lb + 1) {
                    char* endp = nullptr;
                    const long long parsedCap =
                        std::strtoll(ty.substr(lb + 1, rb - lb - 1).c_str(), &endp, 10);
                    if (endp != nullptr && parsedCap > 0) cap = parsedCap;
                }
            }
            std::string sv = v->initText;
            if (sv.size() >= 2 &&
                ((sv.front() == '\'' && sv.back() == '\'') ||
                 (sv.front() == '"' && sv.back() == '"'))) {
                sv = sv.substr(1, sv.size() - 2);
            }
            s.op = ir::OP_SET_VAR_TO_STR;
            s.literal = IrValue::FromStr(std::move(sv));
            s.aux = ir::PackStrAux(cap, wide);
        } else {
            s.op = ir::OP_SET_VAR_TO_LITERAL;
            s.literal = IrValue(v->init);
        }
        block.push_back(std::move(s));
    }
    IrOp done;
    done.op = 1;   // SET_BIT
    done.name1 = flag;
    block.push_back(done);
    IrOp end;
    end.op = 61;   // END_IF（与守卫 51 配对）
    block.push_back(end);

    const size_t prefixLen = block.size();
    body.insert(body.begin(), block.begin(), block.end());
    for (size_t i = prefixLen; i < body.size(); ++i) {
        if (body[i].op >= ir::OP_JMP && body[i].op <= ir::OP_JMP_IF_BIT_SET)
            body[i].literal = IrValue(body[i].literal.AsInt() +
                                      static_cast<long long>(prefixLen));
    }
}

const char* PouLangName(PouLanguage l) {
    switch (l) {
    case PouLanguage::Ld: return "ld";
    case PouLanguage::St: return "st";
    case PouLanguage::Il: return "il";
    case PouLanguage::Fbd: return "fbd";
    case PouLanguage::Sfc: return "sfc";
    case PouLanguage::Ir: return "ir";
    case PouLanguage::Cfc: return "cfc";
    }
    return "st";
}

bool PouLangFromName(const std::string& s, PouLanguage& out) {
    std::string u;
    u.reserve(s.size());
    for (char c : s) u.push_back(static_cast<char>(tolower(static_cast<unsigned char>(c))));
    if (u == "ld") { out = PouLanguage::Ld; return true; }
    if (u == "st") { out = PouLanguage::St; return true; }
    if (u == "il") { out = PouLanguage::Il; return true; }
    if (u == "fbd") { out = PouLanguage::Fbd; return true; }
    if (u == "sfc") { out = PouLanguage::Sfc; return true; }
    if (u == "ir") { out = PouLanguage::Ir; return true; }
    if (u == "cfc") { out = PouLanguage::Cfc; return true; }
    return false;
}

// ---- Devices and applications (the object tree) ----
std::vector<DeviceInstance> EffectiveDevices(const std::vector<DeviceInstance>& devices)
{
    if (!devices.empty()) return devices;
    return std::vector<DeviceInstance>{DeviceInstance{}};
}

int EffectiveActiveDeviceIndex(const ProjectDoc& doc)
{
    const std::vector<DeviceInstance> devs = EffectiveDevices(doc.devices);
    const std::string want = TrimAscii(doc.activeDevice);
    if (!want.empty()) {
        for (size_t i = 0; i < devs.size(); ++i) {
            if (TrimAscii(devs[i].name) == want) return static_cast<int>(i);
        }
    }
    return 0;
}

bool ValidateDevices(const std::vector<DeviceInstance>& devices,
                     const std::string& activeName, std::string& err)
{
    err.clear();
    if (devices.empty()) {
        err = "设备表为空：工程至少要有一台控制器";
        return false;
    }
    // The active device is the download target; an empty name means the first device.
    // Its index is resolved before the loop because the context rules differ for it.
    size_t active = 0;
    const std::string want = TrimAscii(activeName);
    if (!want.empty()) {
        bool found = false;
        for (size_t i = 0; i < devices.size(); ++i) {
            if (TrimAscii(devices[i].name) == want) {
                active = i;
                found = true;
                break;
            }
        }
        if (!found) {
            err = "活动设备「" + want + "」不在设备表里";
            return false;
        }
    }
    int plcs = 0;
    for (size_t i = 0; i < devices.size(); ++i) {
        const DeviceInstance& d = devices[i];
        const std::string where = "第 " + std::to_string(i + 1) + " 台设备";
        const std::string name = TrimAscii(d.name);
        if (name.empty()) {
            err = where + "没有名字";
            return false;
        }
        for (size_t k = 0; k < i; ++k) {
            if (TrimAscii(devices[k].name) == name) {
                err = "设备名「" + name + "」重了（设备名在工程内唯一）";
                return false;
            }
        }
        const DeviceTypeInfo* t = FindDeviceType(d.typeId);
        if (t == nullptr) {
            // Name the id and the fix: a project referring to an uninstalled
            // description must not be opened as "some other controller".
            err = where + "的类型「" + d.typeId +
                  "」不在设备存储库里（先安装设备描述，或改成已安装的类型）";
            return false;
        }
        if (!d.params.is_object()) {
            err = where + "的参数段必须是对象";
            return false;
        }
        std::string perr;
        if (!ValidateDeviceParams(*t, d.params, perr)) {
            err = where + "（" + name + "）：" + perr;
            return false;
        }
        if (t->plc) ++plcs;
        if (i == active) {
            // Two writable copies of the same context is the state this model must
            // never allow: the active device's program and configuration live in
            // ProjectDoc's root fields, and nowhere else.
            if (!d.applications.empty() || !d.activeApplication.empty() ||
                !d.ioConfig.is_null()) {
                err = where + "是活动设备：程序与组态只能存在一处（工程根字段）";
                return false;
            }
            continue;
        }
        // An inactive device carries complete snapshots; none of its applications is
        // loaded, because "loaded" means "the root fields of ProjectDoc".
        if (d.applications.empty()) {
            if (!d.activeApplication.empty()) {
                err = where + "没有应用表却指定了活动应用「" + d.activeApplication + "」";
                return false;
            }
        } else {
            for (size_t a = 0; a < d.applications.size(); ++a) {
                const ApplicationInstance& app = d.applications[a];
                const std::string an = TrimAscii(app.name);
                if (an.empty()) {
                    err = where + "的第 " + std::to_string(a + 1) + " 个应用没有名字";
                    return false;
                }
                if (FindApplicationIndex(d.applications, an) != static_cast<int>(a)) {
                    err = where + "的应用名「" + an + "」重了";
                    return false;
                }
                if (!app.program.is_object()) {
                    err = where + "的应用「" + an +
                          "」没有程序快照（未激活设备不许有装载中的应用）";
                    return false;
                }
            }
            if (!d.activeApplication.empty() &&
                FindApplicationIndex(d.applications, d.activeApplication) < 0) {
                err = where + "的活动应用「" + d.activeApplication + "」不在应用表里";
                return false;
            }
        }
        if (!d.ioConfig.is_null() && !d.ioConfig.is_object()) {
            err = where + "的组态快照必须是对象";
            return false;
        }
    }
    if (plcs == 0) {
        err = "没有 PLC 设备：应用与任务没有落点";
        return false;
    }
    const DeviceTypeInfo* at = FindDeviceType(devices[active].typeId);
    if (at != nullptr && !at->plc) {
        err = "活动设备「" + TrimAscii(devices[active].name) +
              "」不是 PLC：下载与运行没有落点";
        return false;
    }
    return true;
}

bool AddDevice(ProjectDoc& doc, const std::string& name, const std::string& typeId,
               std::string& err)
{
    err.clear();
    const DeviceTypeInfo* t = FindDeviceType(typeId);
    if (t == nullptr) {
        err = "设备类型「" + typeId + "」不在设备存储库里";
        return false;
    }
    // Only PLCs can be inserted: any other type would be a node with no editable
    // configuration and no execution point, i.e. hardware drawn on the tree.
    if (!t->plc) {
        err = "只允许插入 PLC 设备：「" + t->label + "」没有可编辑的组态";
        return false;
    }
    std::vector<DeviceInstance> devs = EffectiveDevices(doc.devices);
    DeviceInstance d;
    d.name = TrimAscii(name);
    d.typeId = typeId;
    // A new device starts empty: its own default application (a snapshot -- it is not
    // loaded, because "loaded" means "the root fields of ProjectDoc") and a default
    // I/O configuration. The active device's context is deliberately not copied: a
    // silent copy of a program is the kind of surprise that ends up downloaded to a
    // machine (see ProjectDoc.hpp).
    ApplicationInstance app;
    app.program = CaptureProgram(ProjectDoc{});
    d.applications.push_back(std::move(app));
    d.activeApplication = "Application";
    devs.push_back(std::move(d));
    std::string why;
    if (!ValidateDevices(devs, doc.activeDevice, why)) {
        err = why;
        return false;
    }
    doc.devices = std::move(devs);
    if (TrimAscii(doc.activeDevice).empty())
        doc.activeDevice = doc.devices.front().name;   // first device becomes active
    return true;
}

bool RemoveDevice(ProjectDoc& doc, size_t index, std::string& err)
{
    err.clear();
    std::vector<DeviceInstance> devs = EffectiveDevices(doc.devices);
    if (index >= devs.size()) {
        err = "设备下标越界";
        return false;
    }
    if (devs.size() <= 1) {
        err = "工程至少要有一台设备";
        return false;
    }
    if (static_cast<int>(index) == EffectiveActiveDeviceIndex(doc)) {
        err = "这是活动设备（下载目标）：先把另一台设为活动设备";
        return false;
    }
    devs.erase(devs.begin() + static_cast<std::ptrdiff_t>(index));
    std::string why;
    if (!ValidateDevices(devs, doc.activeDevice, why)) {
        err = why;
        return false;
    }
    doc.devices = std::move(devs);
    return true;
}

bool RenameDevice(ProjectDoc& doc, size_t index, const std::string& name, std::string& err)
{
    err.clear();
    std::vector<DeviceInstance> devs = EffectiveDevices(doc.devices);
    if (index >= devs.size()) {
        err = "设备下标越界";
        return false;
    }
    const std::string trimmed = TrimAscii(name);
    if (trimmed.empty()) {
        err = "设备名不能为空";
        return false;
    }
    const std::string old = devs[index].name;
    // Validate the whole table rather than the new name alone: renaming can only
    // break the "names are unique" rule, and a per-name check would miss exactly
    // that collision (the user is changing the one name that collides).
    devs[index].name = trimmed;
    // When the renamed device *is* the active one, the validation must see the new
    // name -- otherwise it reports "the active device does not exist" for a rename
    // that is perfectly legal.
    const std::string activeForCheck = TrimAscii(doc.activeDevice) == TrimAscii(old)
                                           ? trimmed
                                           : doc.activeDevice;
    std::string why;
    if (!ValidateDevices(devs, activeForCheck, why)) {
        err = why;
        return false;
    }
    if (TrimAscii(doc.activeDevice) == TrimAscii(old)) doc.activeDevice = trimmed;
    doc.devices = std::move(devs);
    return true;
}

bool SetDeviceType(ProjectDoc& doc, size_t index, const std::string& typeId,
                   std::string& err)
{
    return ReplaceDevice(doc, index, typeId, nullptr, err);
}

namespace {

bool ParamValueFits(const DeviceParamDef& p, const nlohmann::json& v)
{
    switch (p.type) {
        case DeviceParamType::Int: return v.is_number_integer();
        case DeviceParamType::Float: return v.is_number();
        case DeviceParamType::Bool: return v.is_boolean();
        case DeviceParamType::Choice:
        case DeviceParamType::Text: return v.is_string();
    }
    return false;
}

// Configured process-image bytes of one device. The active device keeps its I/O
// configuration in the root fields; an inactive one keeps it in its snapshot.
void DeviceImageBytes(const ProjectDoc& doc, size_t index, int* in, int* out)
{
    const IoConfig def;
    *in = def.inputBytes;
    *out = def.outputBytes;
    const std::vector<DeviceInstance> devs = EffectiveDevices(doc.devices);
    if (index >= devs.size()) return;
    if (static_cast<int>(index) == EffectiveActiveDeviceIndex(doc)) {
        *in = doc.io.inputBytes;
        *out = doc.io.outputBytes;
        return;
    }
    if (!devs[index].ioConfig.is_object()) return;
    const auto it = devs[index].ioConfig.find("io");
    if (it == devs[index].ioConfig.end() || !it->is_object()) return;
    *in = it->value("inputBytes", def.inputBytes);
    *out = it->value("outputBytes", def.outputBytes);
}

}  // namespace

bool ReplaceDevice(ProjectDoc& doc, size_t index, const std::string& typeId,
                   std::vector<std::string>* changes, std::string& err)
{
    err.clear();
    if (changes != nullptr) changes->clear();
    std::vector<DeviceInstance> devs = EffectiveDevices(doc.devices);
    if (index >= devs.size()) {
        err = "设备下标越界";
        return false;
    }
    const DeviceTypeInfo* t = FindDeviceType(typeId);
    if (t == nullptr) {
        err = "设备类型「" + typeId + "」不在设备存储库里";
        return false;
    }
    if (!t->plc) {
        err = "「" + t->label + "」不是 PLC：设备不能换成这个类型";
        return false;
    }
    // Capacity check first: replacing a controller with one that cannot host the
    // configured process image would only fail at download time, on the machine.
    int inBytes = 0;
    int outBytes = 0;
    DeviceImageBytes(doc, index, &inBytes, &outBytes);
    if (t->inputBytes > 0 && inBytes > t->inputBytes) {
        err = "换不了：「" + t->label + "」的输入映像只有 " +
              std::to_string(t->inputBytes) + " 字节，这台设备的组态用了 " +
              std::to_string(inBytes) + " 字节";
        return false;
    }
    if (t->outputBytes > 0 && outBytes > t->outputBytes) {
        err = "换不了：「" + t->label + "」的输出映像只有 " +
              std::to_string(t->outputBytes) + " 字节，这台设备的组态用了 " +
              std::to_string(outBytes) + " 字节";
        return false;
    }

    const nlohmann::json oldParams =
        devs[index].params.is_object() ? devs[index].params : nlohmann::json::object();
    nlohmann::json params = nlohmann::json::object();
    // The address is type-independent: every controller is reached the same way.
    for (const char* k : {"host", "port"}) {
        const auto it = oldParams.find(k);
        if (it != oldParams.end()) params[k] = *it;
    }
    for (const auto& p : t->params) {
        const auto it = oldParams.find(p.key);
        if (it == oldParams.end()) continue;
        if (!ParamValueFits(p, *it)) {
            if (changes != nullptr)
                changes->push_back("参数「" + p.label + "」的值类型与新描述不符，已改回默认");
            continue;
        }
        params[p.key] = *it;
    }
    for (auto it = oldParams.begin(); it != oldParams.end(); ++it) {
        const std::string k = it.key();
        if (k == "host" || k == "port") continue;
        bool declared = false;
        for (const auto& p : t->params)
            if (p.key == k) declared = true;
        if (!declared && changes != nullptr)
            changes->push_back("参数「" + k + "」不存在于新描述里，已丢弃");
    }
    std::vector<std::string> clamps;
    NormalizeDeviceParams(*t, params, &clamps);
    if (changes != nullptr)
        for (auto& c : clamps) changes->push_back(c);

    devs[index].typeId = typeId;
    devs[index].params = std::move(params);
    std::string why;
    if (!ValidateDevices(devs, doc.activeDevice, why)) {
        err = why;
        return false;
    }
    doc.devices = std::move(devs);
    return true;
}

bool SetActiveDevice(ProjectDoc& doc, size_t index, std::string& err)
{
    err.clear();
    std::vector<DeviceInstance> devs = EffectiveDevices(doc.devices);
    if (index >= devs.size()) {
        err = "设备下标越界";
        return false;
    }
    if (doc.devices.empty()) doc.devices = devs;   // materialize an old project
    const int cur = EffectiveActiveDeviceIndex(doc);
    if (static_cast<int>(index) == cur) return true;

    // Work on a copy: the target context must be parsed before anything is mutated,
    // and a broken snapshot must leave the current device open (the same rule as
    // SetActiveApplication).
    ProjectDoc next = doc;
    next.applications = EffectiveApplications(next.applications);
    const int curApp = EffectiveActiveApplicationIndex(next);

    // Save the live context into the device being left: the program into its loaded
    // application, the I/O configuration into the device entry.
    next.applications[static_cast<size_t>(curApp)].program = CaptureProgram(next);
    next.devices[cur].activeApplication =
        next.applications[static_cast<size_t>(curApp)].name;
    next.devices[cur].applications = next.applications;
    next.devices[cur].ioConfig = CaptureDeviceConfig(next);

    // Take the target context out of its entry: from here on it is the live one.
    std::vector<ApplicationInstance> apps = next.devices[index].applications;
    if (apps.empty()) {
        // A device whose context was never written has a default program, not "no
        // program"; an empty table must not turn into a switch failure.
        ApplicationInstance app;
        app.program = CaptureProgram(ProjectDoc{});
        apps.push_back(std::move(app));
    }
    int appIndex = 0;
    if (!next.devices[index].activeApplication.empty()) {
        const int at = FindApplicationIndex(apps, next.devices[index].activeApplication);
        if (at >= 0) appIndex = at;
    }
    const nlohmann::json cfg = next.devices[index].ioConfig.is_object()
                                   ? next.devices[index].ioConfig
                                   : nlohmann::json::object();
    next.devices[index].applications.clear();
    next.devices[index].activeApplication.clear();
    next.devices[index].ioConfig = nullptr;

    if (!apps[static_cast<size_t>(appIndex)].program.is_object()) {
        err = "设备「" + next.devices[index].name + "」的应用「" +
              apps[static_cast<size_t>(appIndex)].name + "」没有程序快照";
        return false;
    }
    if (!ApplyProgram(next, apps[static_cast<size_t>(appIndex)].program, err)) {
        err = "设备「" + next.devices[index].name + "」的程序快照读不出来：" + err;
        return false;
    }
    if (!ApplyDeviceConfig(next, cfg, err)) {
        err = "设备「" + next.devices[index].name + "」的组态读不出来：" + err;
        return false;
    }
    apps[static_cast<size_t>(appIndex)].program = nullptr;
    next.applications = std::move(apps);
    next.activeApplication = next.applications[static_cast<size_t>(appIndex)].name;
    next.activeDevice = next.devices[index].name;

    std::string why;
    if (!ValidateDevices(next.devices, next.activeDevice, why)) {
        err = why;
        return false;
    }
    doc = std::move(next);
    return true;
}

std::string DeviceHost(const DeviceInstance& device)
{
    if (!device.params.is_object()) return {};
    const auto it = device.params.find("host");
    if (it == device.params.end() || !it->is_string()) return {};
    return TrimAscii(it->get<std::string>());
}

int DevicePort(const DeviceInstance& device)
{
    if (!device.params.is_object()) return 0;
    const auto it = device.params.find("port");
    if (it == device.params.end() || !it->is_number_integer()) return 0;
    return it->get<int>();
}

bool SetDeviceAddress(DeviceInstance& device, const std::string& host, int port,
                      std::string& err)
{
    err.clear();
    const std::string h = TrimAscii(host);
    if (port < 0 || port > 65535) {
        err = "端口必须在 1..65535（0 = 不填）";
        return false;
    }
    if (h.empty() && port != 0) {
        err = "填了端口却没有设备地址";
        return false;
    }
    nlohmann::json params = device.params.is_object() ? device.params
                                                      : nlohmann::json::object();
    if (h.empty()) {
        params.erase("host");
        params.erase("port");
    } else {
        params["host"] = h;
        if (port != 0) params["port"] = port;
        else params.erase("port");
    }
    device.params = std::move(params);
    return true;
}

// ---- Applications ----
std::vector<ApplicationInstance> EffectiveApplications(
    const std::vector<ApplicationInstance>& apps)
{
    if (!apps.empty()) return apps;
    return std::vector<ApplicationInstance>{ApplicationInstance{}};
}

int FindApplicationIndex(const std::vector<ApplicationInstance>& apps,
                         const std::string& name)
{
    const std::string want = LowerAscii(TrimAscii(name));
    if (want.empty()) return -1;
    for (size_t i = 0; i < apps.size(); ++i) {
        if (LowerAscii(TrimAscii(apps[i].name)) == want) return static_cast<int>(i);
    }
    return -1;
}

int EffectiveActiveApplicationIndex(const ProjectDoc& doc)
{
    const std::vector<ApplicationInstance> apps = EffectiveApplications(doc.applications);
    const std::string want = TrimAscii(doc.activeApplication);
    if (!want.empty()) {
        for (size_t i = 0; i < apps.size(); ++i) {
            if (LowerAscii(TrimAscii(apps[i].name)) == LowerAscii(want))
                return static_cast<int>(i);
        }
    }
    return 0;
}

bool AddApplication(ProjectDoc& doc, const std::string& name, std::string& err)
{
    err.clear();
    const std::string trimmed = TrimAscii(name);
    if (trimmed.empty()) {
        err = "应用名不能为空";
        return false;
    }
    doc.applications = EffectiveApplications(doc.applications);
    if (FindApplicationIndex(doc.applications, trimmed) >= 0) {
        err = "应用名「" + trimmed + "」重了（应用名在工程内唯一）";
        return false;
    }
    ApplicationInstance app;
    app.name = trimmed;
    // A new application starts empty rather than as a copy of the current one: a copy
    // is a different feature (template/snapshot) and silently duplicating a program is
    // the kind of surprise that ends up downloaded to a machine.
    app.program = CaptureProgram(ProjectDoc{});
    doc.applications.push_back(std::move(app));
    return true;
}

bool RemoveApplication(ProjectDoc& doc, size_t index, std::string& err)
{
    err.clear();
    doc.applications = EffectiveApplications(doc.applications);
    if (index >= doc.applications.size()) {
        err = "应用下标越界";
        return false;
    }
    if (doc.applications.size() <= 1) {
        err = "工程至少要有一个应用";
        return false;
    }
    if (static_cast<int>(index) == EffectiveActiveApplicationIndex(doc)) {
        err = "这是活动应用：先切换到别的应用再删除";
        return false;
    }
    doc.applications.erase(doc.applications.begin() + static_cast<std::ptrdiff_t>(index));
    return true;
}

bool RenameApplication(ProjectDoc& doc, size_t index, const std::string& name,
                       std::string& err)
{
    err.clear();
    doc.applications = EffectiveApplications(doc.applications);
    if (index >= doc.applications.size()) {
        err = "应用下标越界";
        return false;
    }
    const std::string trimmed = TrimAscii(name);
    if (trimmed.empty()) {
        err = "应用名不能为空";
        return false;
    }
    const int clash = FindApplicationIndex(doc.applications, trimmed);
    if (clash >= 0 && clash != static_cast<int>(index)) {
        err = "应用名「" + trimmed + "」重了（应用名在工程内唯一）";
        return false;
    }
    if (static_cast<int>(index) == EffectiveActiveApplicationIndex(doc))
        doc.activeApplication = trimmed;
    doc.applications[index].name = trimmed;
    return true;
}

namespace {

nlohmann::json LocalHsioToJson(const LocalHsioConfig& localHsio) {
    nlohmann::json lh;
    nlohmann::json hscArr = nlohmann::json::array();
    for (int i = 0; i < LocalHsioConfig::kHscCount; ++i)
        hscArr.push_back(localHsio.hsc[i]);
    lh["hsc"] = std::move(hscArr);
    nlohmann::json pwmArr = nlohmann::json::array();
    for (int i = 0; i < LocalHsioConfig::kPwmCount; ++i)
        pwmArr.push_back(localHsio.pwm[i]);
    lh["pwm"] = std::move(pwmArr);
    lh["generalFilterMs"] = localHsio.generalFilterMs;
    lh["highSpeedFilterNs200"] = localHsio.highSpeedFilterNs200;
    lh["holdOnStop"] = localHsio.holdOnStop;
    nlohmann::json freqArr = nlohmann::json::array();
    for (int i = 0; i < LocalHsioConfig::kPwmCount; ++i)
        freqArr.push_back(localHsio.pwmFreq[i]);
    lh["pwmFreq"] = std::move(freqArr);
    nlohmann::json dutyArr = nlohmann::json::array();
    for (int i = 0; i < LocalHsioConfig::kPwmCount; ++i)
        dutyArr.push_back(localHsio.pwmDuty[i]);
    lh["pwmDuty"] = std::move(dutyArr);
    nlohmann::json presetArr = nlohmann::json::array();
    for (int i = 0; i < LocalHsioConfig::kYCount; ++i)
        presetArr.push_back(localHsio.yPreset[i]);
    lh["yPreset"] = std::move(presetArr);
    return lh;
}

nlohmann::json DeviceConfigToJson(const ProjectDoc& doc) {
    nlohmann::json out = nlohmann::json::object();
    out["format"] = 6;
    out["ethercat"] = EtherCatToJson(doc.ethercat);
    out["io"] = IoToJson(doc.io);
    out["network"] = NetworkToJson(doc.network);
    out["memory"] = MemoryToJson(doc.memory);
    if (!doc.localHsio.IsDefault())
        out["localHsio"] = LocalHsioToJson(doc.localHsio);
    return out;
}

nlohmann::json ProgramToJson(const ProjectDoc& doc) {
    nlohmann::json j;
    j["format"] = 6;
    // 顶层 ladder/ir = 首个 LD POU 的镜像（旧版运行时/工具兼容；新版按 POU 读取）
    const PouDoc* firstLd = nullptr;
    for (const auto& p : doc.pous)
        if (p.language == PouLanguage::Ld) { firstLd = &p; break; }
    j["ladder"] = firstLd != nullptr ? firstLd->ladder : nlohmann::json::object();
    nlohmann::json pousArr = nlohmann::json::array();
    for (const auto& p : doc.pous) pousArr.push_back(PouToJson(p));
    j["pous"] = std::move(pousArr);
    if (!doc.pouFolders.empty()) j["pouFolders"] = doc.pouFolders;
    nlohmann::json globalsArr = nlohmann::json::array();
    for (const auto& v : doc.globals) globalsArr.push_back(VarDeclToJson(v));
    j["globals"] = std::move(globalsArr);
    nlohmann::json tasksArr = nlohmann::json::array();
    for (const auto& t : doc.tasks) {
        nlohmann::json tj = {{"name", t.name}, {"intervalUs", t.intervalUs},
                             {"priority", t.priority}, {"watchdogUs", t.watchdogUs}};
        if (t.type != TaskType::Cyclic) tj["type"] = TaskTypeName(t.type);
        if (t.type == TaskType::ExternalEvent) tj["single"] = true;
        if (!t.eventVar.empty()) tj["eventVar"] = t.eventVar;
        if (!t.watchdogEnable) tj["watchdogEnable"] = false;
        if (t.watchdogSensitivity != 1) tj["watchdogSensitivity"] = t.watchdogSensitivity;
        if (!t.autoStart) tj["autoStart"] = false;
        tj["pous"] = t.pous;
        tasksArr.push_back(std::move(tj));
    }
    j["tasks"] = std::move(tasksArr);
    if (!doc.stTypes.empty()) j["stTypes"] = doc.stTypes;
    if (!doc.configText.empty()) j["config"] = doc.configText;
    if (!doc.libraries.empty()) {
        nlohmann::json libArr = nlohmann::json::array();
        for (const auto& l : doc.libraries) {
            nlohmann::json lj;
            lj["name"] = l.name;
            if (!l.version.empty())  lj["version"] = l.version;
            if (!l.vendor.empty())   lj["vendor"] = l.vendor;
            if (!l.file.empty())     lj["file"] = l.file;
            if (!l.constraint.empty()) lj["constraint"] = l.constraint;
            if (!l.dependencies.empty()) {
                nlohmann::json deps = nlohmann::json::array();
                for (const auto& d : l.dependencies) {
                    nlohmann::json dj;
                    dj["name"] = d.name;
                    if (!d.constraint.empty()) dj["constraint"] = d.constraint;
                    deps.push_back(std::move(dj));
                }
                lj["dependencies"] = std::move(deps);
            }
            if (!l.pous.empty())     lj["pous"] = l.pous;
            if (!l.types.empty())    lj["types"] = l.types;
            if (!l.globals.empty())  lj["globals"] = l.globals;
            if (!l.params.empty()) {
                nlohmann::json parr = nlohmann::json::array();
                for (const auto& lp : l.params) {
                    nlohmann::json pj;
                    pj["name"] = lp.name;
                    if (!lp.type.empty()) pj["type"] = lp.type;
                    pj["defaultValue"] = lp.defaultValue;
                    pj["value"] = lp.value;
                    if (!lp.description.empty()) pj["description"] = lp.description;
                    parr.push_back(std::move(pj));
                }
                lj["params"] = std::move(parr);
            }
            libArr.push_back(std::move(lj));
        }
        j["libraries"] = std::move(libArr);
    }
    j["ir"] = IrToJson(firstLd != nullptr ? firstLd->ir : IrProgram{});
    if (!doc.edgeMonitor.empty()) {
        nlohmann::json emArr = nlohmann::json::array();
        for (const auto& e : doc.edgeMonitor) {
            nlohmann::json ej;
            ej["name"] = e.name;
            if (!e.condition.empty()) ej["condition"] = e.condition;
            if (!e.comment.empty())   ej["comment"] = e.comment;
            emArr.push_back(std::move(ej));
        }
        j["edgeMonitor"] = std::move(emArr);
    }
    if (!doc.symbols.IsDefault()) {
        nlohmann::json sy = nlohmann::json::object();
        if (!doc.symbols.exclude.empty()) {
            nlohmann::json ex = nlohmann::json::array();
            for (const auto& n : doc.symbols.exclude) ex.push_back(n);
            sy["exclude"] = std::move(ex);
        }
        if (!doc.symbols.readOnly.empty()) {
            nlohmann::json ro = nlohmann::json::array();
            for (const auto& n : doc.symbols.readOnly) ro.push_back(n);
            sy["readOnly"] = std::move(ro);
        }
        if (!doc.symbols.readWrite.empty()) {
            nlohmann::json rw = nlohmann::json::array();
            for (const auto& n : doc.symbols.readWrite) rw.push_back(n);
            sy["readWrite"] = std::move(rw);
        }
        if (!doc.symbols.writeOnly.empty()) {
            nlohmann::json wo = nlohmann::json::array();
            for (const auto& n : doc.symbols.writeOnly) wo.push_back(n);
            sy["writeOnly"] = std::move(wo);
        }
        j["symbols"] = std::move(sy);
    }
    if (!doc.alarms.IsDefault()) {
        if (!doc.alarms.classes.empty()) {
            nlohmann::json carr = nlohmann::json::array();
            for (const auto& c : doc.alarms.classes) {
                nlohmann::json cj = {{"name", c.name},
                                     {"priority", c.priority},
                                     {"ack", AlarmAckMethodName(c.ack)}};
                if (c.archiving) cj["archiving"] = true;
                if (c.acknowledgeSeparately) cj["acknowledgeSeparately"] = true;
                if (!c.minAckGroup.empty()) cj["minAckGroup"] = c.minAckGroup;
                if (!c.displayOptions.empty()) {
                    nlohmann::json darr = nlohmann::json::array();
                    for (const auto& d : c.displayOptions) {
                        nlohmann::json dj = {{"state", d.state}};
                        if (!d.fgColor.empty()) dj["fgColor"] = d.fgColor;
                        if (!d.bgColor.empty()) dj["bgColor"] = d.bgColor;
                        if (!d.fontName.empty()) dj["fontName"] = d.fontName;
                        if (d.fontSize > 0) dj["fontSize"] = d.fontSize;
                        if (d.bold) dj["bold"] = true;
                        if (d.italic) dj["italic"] = true;
                        if (!d.bitmap.empty()) dj["bitmap"] = d.bitmap;
                        if (d.transparent) dj["transparent"] = true;
                        if (!d.transparentColor.empty()) dj["transparentColor"] = d.transparentColor;
                        darr.push_back(std::move(dj));
                    }
                    cj["displayOptions"] = std::move(darr);
                }
                if (!c.notificationActions.empty()) {
                    nlohmann::json narr = nlohmann::json::array();
                    for (const auto& na : c.notificationActions) {
                        nlohmann::json nj = {{"type", na.type}, {"target", na.target}};
                        if (!na.value.empty()) nj["value"] = na.value;
                        if (!na.transitions.empty()) nj["transitions"] = na.transitions;
                        if (!na.deactivation.empty()) nj["deactivation"] = na.deactivation;
                        narr.push_back(std::move(nj));
                    }
                    cj["notificationActions"] = std::move(narr);
                }
                carr.push_back(std::move(cj));
            }
            j["alarmClasses"] = std::move(carr);
        }
        auto alarmToJson = [](const AlarmDef& a) {
            nlohmann::json aj = {{"name", a.name}, {"var", a.var},
                                 {"kind", AlarmKindName(a.kind)}};
            if (!a.message.empty()) aj["message"] = a.message;
            if (LowerAscii(TrimAscii(a.className)) != "error")
                aj["class"] = a.className;
            if (a.kind == AlarmKind::Above || a.kind == AlarmKind::Below ||
                a.kind == AlarmKind::InArea || a.kind == AlarmKind::OutOfArea) {
                aj["limit"] = a.limit;
                if (!a.limitOp.empty()) aj["limitOp"] = a.limitOp;
                if (a.kind == AlarmKind::InArea || a.kind == AlarmKind::OutOfArea) {
                    aj["limitHigh"] = a.limitHigh;
                    if (!a.limitHighOp.empty()) aj["limitHighOp"] = a.limitHighOp;
                }
                if (a.deadband != 0.0) aj["deadband"] = a.deadband;
            }
            if (a.delayMs != 0) aj["delayMs"] = a.delayMs;
            if (a.minPendingTimeMs != 0) aj["minPendingTimeMs"] = a.minPendingTimeMs;
            if (!a.enabled) aj["enabled"] = false;
            if (!a.higherPrioName.empty()) aj["higherPrio"] = a.higherPrioName;
            if (!a.deactivation.empty()) aj["deactivation"] = a.deactivation;
            if (!a.latchVars.empty()) aj["latchVars"] = a.latchVars;
            return aj;
        };
        auto textListToJson = [](const AlarmTextList& list) {
            nlohmann::json tl = {{"defaultLanguage", list.defaultLanguage}};
            if (!list.languages.empty()) tl["languages"] = list.languages;
            nlohmann::json rows = nlohmann::json::array();
            for (const auto& r : list.rows) {
                nlohmann::json rj = {{"id", r.id}};
                if (!r.text.empty()) rj["text"] = r.text;
                if (!r.texts.empty()) rj["texts"] = r.texts;
                rows.push_back(std::move(rj));
            }
            if (!rows.empty()) tl["rows"] = std::move(rows);
            return tl;
        };
        if (!doc.alarms.groups.empty()) {
            nlohmann::json garr = nlohmann::json::array();
            for (const auto& g : doc.alarms.groups) {
                nlohmann::json gj = {{"name", g.name}};
                if (!g.deactivation.empty()) gj["deactivation"] = g.deactivation;
                if (!g.textListName.empty())
                    gj["textListRef"] = g.textListName;
                else if (!g.textList.IsDefault())
                    gj["textList"] = textListToJson(g.textList);
                if (!g.storageName.empty()) gj["storageRef"] = g.storageName;
                if (!g.alarms.empty()) {
                    nlohmann::json inner = nlohmann::json::array();
                    for (const auto& a : g.alarms) inner.push_back(alarmToJson(a));
                    gj["alarms"] = std::move(inner);
                }
                garr.push_back(std::move(gj));
            }
            j["alarmGroups"] = std::move(garr);
        }
        if (!doc.alarms.storage.IsDefault()) {
            nlohmann::json sj = {{"limit", AlarmStorageLimitName(doc.alarms.storage.limit)}};
            if (doc.alarms.storage.limit == AlarmStorageLimit::Count)
                sj["count"] = doc.alarms.storage.count;
            else if (doc.alarms.storage.limit == AlarmStorageLimit::Size)
                sj["sizeKb"] = doc.alarms.storage.sizeKb;
            if (!doc.alarms.storage.path.empty())
                sj["path"] = doc.alarms.storage.path;
            if (!doc.alarms.storage.subdirectory.empty())
                sj["subdirectory"] = doc.alarms.storage.subdirectory;
            if (doc.alarms.storage.stopWhenFull)
                sj["stopWhenFull"] = true;
            j["alarmStorage"] = std::move(sj);
        }
        if (!doc.alarms.ungrouped.empty()) {
            nlohmann::json arr = nlohmann::json::array();
            for (const auto& a : doc.alarms.ungrouped) arr.push_back(alarmToJson(a));
            j["alarms"] = std::move(arr);
        }
        if (!doc.alarms.textLists.empty()) {
            nlohmann::json arr = nlohmann::json::array();
            for (const auto& t : doc.alarms.textLists) {
                nlohmann::json tj = textListToJson(t.list);
                tj["name"] = t.name;
                arr.push_back(std::move(tj));
            }
            j["alarmTextLists"] = std::move(arr);
        }
        if (!doc.alarms.storages.empty()) {
            nlohmann::json arr = nlohmann::json::array();
            for (const auto& s : doc.alarms.storages) {
                nlohmann::json sj = {{"name", s.name},
                                     {"limit", AlarmStorageLimitName(s.config.limit)}};
                if (s.config.limit == AlarmStorageLimit::Count)
                    sj["count"] = s.config.count;
                else if (s.config.limit == AlarmStorageLimit::Size)
                    sj["sizeKb"] = s.config.sizeKb;
                if (!s.config.path.empty())
                    sj["path"] = s.config.path;
                if (!s.config.subdirectory.empty())
                    sj["subdirectory"] = s.config.subdirectory;
                if (s.config.stopWhenFull)
                    sj["stopWhenFull"] = true;
                arr.push_back(std::move(sj));
            }
            j["alarmStorages"] = std::move(arr);
        }
    }
    if (!doc.recipes.IsDefault()) {
        nlohmann::json rj = nlohmann::json::object();
        if (!doc.recipes.activeGroup.empty()) rj["activeGroup"] = doc.recipes.activeGroup;
        if (!doc.recipes.active.empty()) rj["active"] = doc.recipes.active;
        if (doc.recipes.rangePolicy != RecipeRangePolicy::WriteAsIs)
            rj["rangePolicy"] = RecipeRangePolicyName(doc.recipes.rangePolicy);
        if (doc.recipes.autoActivateOnDownload) rj["autoActivateOnDownload"] = true;
        nlohmann::json groups = nlohmann::json::array();
        for (const auto& g : doc.recipes.groups) {
            nlohmann::json gj = {{"name", g.name}};
            if (!g.storagePath.empty()) gj["storagePath"] = g.storagePath;
            if (!g.fileExtension.empty() && g.fileExtension != ".txtrecipe")
                gj["fileExtension"] = g.fileExtension;
            if (!g.autoSave) gj["autoSave"] = false;
            if (!g.overwriteExisting) gj["overwriteExisting"] = false;
            if (!g.params.empty()) {
                nlohmann::json params = nlohmann::json::array();
                for (const auto& p : g.params) {
                    nlohmann::json pj = {{"var", p.var}};
                    if (!p.comment.empty()) pj["comment"] = p.comment;
                    if (!p.min.empty()) pj["min"] = p.min;
                    if (!p.max.empty()) pj["max"] = p.max;
                    if (!p.type.empty()) pj["type"] = p.type;
                    params.push_back(std::move(pj));
                }
                gj["params"] = std::move(params);
            }
            if (!g.recipes.empty()) {
                nlohmann::json items = nlohmann::json::array();
                for (const auto& r : g.recipes) {
                    nlohmann::json item = {{"name", r.name}};
                    if (!r.comment.empty()) item["comment"] = r.comment;
                    nlohmann::json vals = nlohmann::json::array();
                    for (const auto& v : r.values)
                        vals.push_back(nlohmann::json{{"var", v.var}, {"value", v.value}});
                    item["values"] = std::move(vals);
                    items.push_back(std::move(item));
                }
                gj["items"] = std::move(items);
            }
            groups.push_back(std::move(gj));
        }
        rj["groups"] = std::move(groups);
        j["recipes"] = std::move(rj);
    }
    if (!doc.visualizations.pages.empty()) {
        nlohmann::json pages = nlohmann::json::array();
        for (const auto& p : doc.visualizations.pages) {
            nlohmann::json pj = {{"name", p.name},
                                 {"width", p.width},
                                 {"height", p.height}};
            if (!p.background.empty()) pj["background"] = p.background;
            if (!p.background2.empty()) pj["background2"] = p.background2;
            if (p.gradient != 0) pj["gradient"] = p.gradient;
            if (!p.showGrid) pj["showGrid"] = false;
            if (p.gridSize != 20) pj["gridSize"] = p.gridSize;
            if (!p.backgroundImage.empty()) {
                pj["backgroundImage"] = p.backgroundImage;
                if (p.backgroundImageMode != 0)
                    pj["backgroundImageMode"] = HmiImageModeName(
                        static_cast<HmiImageMode>(p.backgroundImageMode));
            }
            if (!p.language.empty()) pj["language"] = p.language;
            nlohmann::json els = nlohmann::json::array();
            for (const auto& e : p.elements) {
                nlohmann::json ej = {{"type", HmiElementTypeName(e.type)},
                                     {"x", e.x}, {"y", e.y},
                                     {"w", e.w}, {"h", e.h}};
                if (!e.text.empty()) ej["text"] = e.text;
                if (!e.var.empty()) ej["var"] = e.var;
                if (e.z != 0) ej["z"] = e.z;
                if (e.rotation != 0) ej["rotation"] = e.rotation;
                if (e.locked) ej["locked"] = true;
                if (!e.groupId.empty()) ej["groupId"] = e.groupId;
                if (!e.invisibleVar.empty()) ej["invisibleVar"] = e.invisibleVar;
                if (!e.colorVar.empty()) ej["colorVar"] = e.colorVar;
                if (!e.disableVar.empty()) ej["disableVar"] = e.disableVar;
                if (!e.xOffsetVar.empty()) ej["xOffsetVar"] = e.xOffsetVar;
                if (!e.yOffsetVar.empty()) ej["yOffsetVar"] = e.yOffsetVar;
                if (e.fontSize != 0) ej["fontSize"] = e.fontSize;
                if (e.fontBold) ej["fontBold"] = true;
                if (e.textAlign != 0) ej["textAlign"] = e.textAlign;
                if (!e.tooltip.empty()) ej["tooltip"] = e.tooltip;
                if (!e.format.empty()) ej["format"] = e.format;
                if (!e.fgColor.empty()) ej["fgColor"] = e.fgColor;
                if (!e.bgColor.empty()) ej["bgColor"] = e.bgColor;
                if (e.borderWidth != 2) ej["borderWidth"] = e.borderWidth;
                if (e.borderStyle != 0) ej["borderStyle"] = e.borderStyle;
                if (e.cornerRadius != 0) ej["cornerRadius"] = e.cornerRadius;
                if (e.type == HmiElementType::Image) {
                    if (!e.image.empty()) ej["image"] = e.image;
                    if (e.imageMode != 0)
                        ej["imageMode"] = HmiImageModeName(
                            static_cast<HmiImageMode>(e.imageMode));
                }
                if (e.type == HmiElementType::Button) {
                    if (!e.image.empty()) ej["image"] = e.image;
                    if (!e.imagePressed.empty()) ej["imagePressed"] = e.imagePressed;
                }
                if (!e.blinkVar.empty()) ej["blinkVar"] = e.blinkVar;
                if (e.type == HmiElementType::Button && !e.buttonToggle)
                    ej["buttonToggle"] = false;
                if (e.type == HmiElementType::Button && !e.page.empty())
                    ej["page"] = e.page;
                if (e.type == HmiElementType::Trend) {
                    if (e.trendWindow != 60) ej["trendWindow"] = e.trendWindow;
                    if (!e.trendVars.empty()) ej["trendVars"] = e.trendVars;
                }
                if (e.type == HmiElementType::Bar || e.type == HmiElementType::Trend ||
                    e.type == HmiElementType::Slider || e.type == HmiElementType::Input ||
                    e.type == HmiElementType::Gauge) {
                    ej["min"] = e.min;
                    ej["max"] = e.max;
                }
                if (IsAlarmHmiElement(e.type)) {
                    if (LowerAscii(TrimAscii(e.alarmFilter)) != "__all")
                        ej["alarmFilter"] = e.alarmFilter;
                    if (e.alarmHistory) ej["alarmHistory"] = true;
                    if (e.type == HmiElementType::AlarmBanner &&
                        e.bannerCriterion != HmiAlarmBannerCriterion::Newest)
                        ej["bannerCriterion"] = HmiAlarmBannerCriterionName(e.bannerCriterion);
                    if (e.type == HmiElementType::AlarmTable) {
                        if (!e.alarmClasses.empty()) ej["alarmClasses"] = e.alarmClasses;
                        if (e.alarmPriorityFrom != 0)
                            ej["alarmPriorityFrom"] = e.alarmPriorityFrom;
                        if (e.alarmPriorityTo != 255)
                            ej["alarmPriorityTo"] = e.alarmPriorityTo;
                        if (!e.alarmSortColumnVar.empty())
                            ej["alarmSortColumnVar"] = e.alarmSortColumnVar;
                        if (!e.alarmSortDirVar.empty())
                            ej["alarmSortDirVar"] = e.alarmSortDirVar;
                        if (!e.alarmColumns.empty()) {
                            nlohmann::json cols = nlohmann::json::array();
                            for (const auto& col : e.alarmColumns) {
                                nlohmann::json cj{
                                    {"type", HmiAlarmColumnTypeName(col.type)}};
                                if (!col.header.empty()) cj["header"] = col.header;
                                if (col.width != 0) cj["width"] = col.width;
                                if (col.align != 0) cj["align"] = col.align;
                                if (col.color >= 0) cj["color"] = col.color;
                                if (col.type == HmiAlarmColumnType::MessageN)
                                    cj["messageIndex"] = col.messageIndex;
                                cols.push_back(std::move(cj));
                            }
                            ej["alarmColumns"] = std::move(cols);
                        }
                        if (!e.showRowHeader) ej["showRowHeader"] = false;
                        if (e.rowHeaderWidth != 28) ej["rowHeaderWidth"] = e.rowHeaderWidth;
                        if (!e.showColumnHeader) ej["showColumnHeader"] = false;
                        if (e.rowHeight != 20) ej["rowHeight"] = e.rowHeight;
                        if (e.scrollBarSize != 0) ej["scrollBarSize"] = e.scrollBarSize;
                        if (e.wrapMessages) ej["wrapMessages"] = true;
                        if (e.dateFormat != "MM-dd") ej["dateFormat"] = e.dateFormat;
                        if (e.timeFormat != "HH:mm:ss") ej["timeFormat"] = e.timeFormat;
                    }
                } else if (e.color != 0) {
                    ej["color"] = e.color;
                }
                els.push_back(std::move(ej));
            }
            pj["elements"] = std::move(els);
            pages.push_back(std::move(pj));
        }
        j["visualizations"] = std::move(pages);
    }
    if (!doc.visualizations.images.empty()) {
        nlohmann::json imgs = nlohmann::json::array();
        for (const auto& img : doc.visualizations.images) {
            nlohmann::json ij{{"name", img.name}, {"data", img.data}};
            if (img.w > 0 && img.h > 0) {
                ij["w"] = img.w;
                ij["h"] = img.h;
            }
            imgs.push_back(std::move(ij));
        }
        j["visuImages"] = std::move(imgs);
    }
    if (!doc.traces.empty()) {
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& t : doc.traces) {
            nlohmann::json tj{{"vars", t.vars},
                              {"decimation", t.decimation},
                              {"capacity", t.capacity},
                              {"triggerVar", t.triggerVar},
                              {"triggerEdge", t.triggerEdge},
                              {"triggerLevel", t.triggerLevel},
                              {"triggerTolerance", t.triggerTolerance},
                              {"postTrigger", t.postTrigger}};
            if (t.name != "Trace") tj["name"] = t.name;
            if (!t.task.empty()) tj["task"] = t.task;
            if (!t.triggerExpr.empty()) tj["triggerExpr"] = t.triggerExpr;
            if (t.triggerHysteresis != 0.0) tj["triggerHysteresis"] = t.triggerHysteresis;
            if (t.preTrigger > 0) tj["preTrigger"] = t.preTrigger;
            if (t.repeatTrigger) tj["repeatTrigger"] = true;
            arr.push_back(std::move(tj));
        }
        j["traces"] = std::move(arr);
    }
    if (doc.extraKeys.is_object()) {
        for (auto it = doc.extraKeys.begin(); it != doc.extraKeys.end(); ++it)
            if (!j.contains(it.key())) j[it.key()] = it.value();
    }
    return j;
}

} // namespace

nlohmann::json CaptureProgram(const ProjectDoc& doc)
{
    return ProgramToJson(doc);
}

bool ApplyProgram(ProjectDoc& doc, const nlohmann::json& snapshot, std::string& err)
{
    err.clear();
    if (!snapshot.is_object()) {
        err = "程序快照不是对象";
        return false;
    }
    ProjectDoc tmp;
    std::string perr;
    if (!ProjectDoc::FromJson(snapshot, tmp, perr)) {
        err = perr;
        return false;
    }
    // The complete list of what belongs to an application. A field missing here is
    // lost when switching applications -- the round-trip judgment in common_test
    // compares ToJson() before and after a switch, so a new field cannot be forgotten
    // silently.
    doc.ladder = std::move(tmp.ladder);
    doc.ir = std::move(tmp.ir);
    doc.pous = std::move(tmp.pous);
    doc.pouFolders = std::move(tmp.pouFolders);
    doc.globals = std::move(tmp.globals);
    doc.tasks = std::move(tmp.tasks);
    doc.stTypes = std::move(tmp.stTypes);
    doc.configText = std::move(tmp.configText);
    doc.libraries = std::move(tmp.libraries);
    doc.edgeMonitor = std::move(tmp.edgeMonitor);
    doc.symbols = std::move(tmp.symbols);
    doc.alarms = std::move(tmp.alarms);
    doc.recipes = std::move(tmp.recipes);
    doc.visualizations = std::move(tmp.visualizations);
    doc.traces = std::move(tmp.traces);
    doc.extraKeys = std::move(tmp.extraKeys);
    for (const auto& w : tmp.loadWarnings) doc.loadWarnings.push_back(w);
    return true;
}

nlohmann::json CaptureDeviceConfig(const ProjectDoc& doc)
{
    return DeviceConfigToJson(doc);
}

bool ApplyDeviceConfig(ProjectDoc& doc, const nlohmann::json& config, std::string& err)
{
    err.clear();
    if (!config.is_object()) {
        err = "设备组态快照不是对象";
        return false;
    }
    // An empty snapshot means "all defaults" (a device added before it ever had a
    // configuration). Parsing it would fail on the missing `format` key for no reason.
    ProjectDoc tmp;
    if (!config.empty()) {
        std::string perr;
        if (!ProjectDoc::FromJson(config, tmp, perr)) {
            err = perr;
            return false;
        }
    }
    doc.io = std::move(tmp.io);
    doc.ethercat = std::move(tmp.ethercat);
    doc.network = std::move(tmp.network);
    doc.memory = std::move(tmp.memory);
    doc.localHsio = std::move(tmp.localHsio);
    return true;
}

bool SetActiveApplication(ProjectDoc& doc, size_t index, std::string& err)
{
    err.clear();
    doc.applications = EffectiveApplications(doc.applications);
    if (index >= doc.applications.size()) {
        err = "应用下标越界";
        return false;
    }
    const int cur = EffectiveActiveApplicationIndex(doc);
    if (static_cast<int>(index) == cur) return true;
    const std::string target = doc.applications[index].name;
    if (!doc.applications[index].program.is_object()) {
        err = "应用「" + target + "」没有程序快照";
        return false;
    }
    // Parse the target first: a broken snapshot must leave the project untouched
    // (the editor shows `err` and keeps the current application open).
    const nlohmann::json source = CaptureProgram(doc);
    if (!ApplyProgram(doc, doc.applications[index].program, err)) {
        err = "应用「" + target + "」的程序快照读不出来：" + err;
        return false;
    }
    doc.applications[static_cast<size_t>(cur)].program = source;
    doc.applications[index].program = nullptr;
    doc.activeApplication = target;
    return true;
}

// ---- Alarms / recipes / visualization (the product-face trio: configuration in the
// project, state on the device) ----

const char* AlarmKindName(AlarmKind k)
{
    switch (k) {
        case AlarmKind::Digital:   return "digital";
        case AlarmKind::Above:     return "above";
        case AlarmKind::Below:     return "below";
        case AlarmKind::Change:    return "change";
        case AlarmKind::InArea:    return "in_area";
        case AlarmKind::OutOfArea: return "out_of_area";
        case AlarmKind::Event:     return "event";
    }
    return "digital";
}

bool AlarmKindFromName(const std::string& s, AlarmKind& out)
{
    const std::string low = LowerAscii(TrimAscii(s));
    if (low == "digital")     { out = AlarmKind::Digital;   return true; }
    if (low == "above")       { out = AlarmKind::Above;     return true; }
    if (low == "below")       { out = AlarmKind::Below;     return true; }
    if (low == "change")      { out = AlarmKind::Change;    return true; }
    if (low == "in_area")     { out = AlarmKind::InArea;    return true; }
    if (low == "out_of_area") { out = AlarmKind::OutOfArea; return true; }
    if (low == "event")       { out = AlarmKind::Event;     return true; }
    return false;
}

const char* AlarmAckMethodName(AlarmAckMethod m)
{
    switch (m) {
        case AlarmAckMethod::Ack:       return "ack";
        case AlarmAckMethod::Rep:       return "rep";
        case AlarmAckMethod::RepAck:    return "rep_ack";
        case AlarmAckMethod::AckRep:    return "ack_rep";
        case AlarmAckMethod::AckRepAck: return "ack_rep_ack";
    }
    return "ack";
}

bool AlarmAckMethodFromName(const std::string& s, AlarmAckMethod& out)
{
    const std::string low = LowerAscii(TrimAscii(s));
    if (low == "ack")         { out = AlarmAckMethod::Ack;       return true; }
    if (low == "rep")         { out = AlarmAckMethod::Rep;       return true; }
    if (low == "rep_ack")     { out = AlarmAckMethod::RepAck;    return true; }
    if (low == "ack_rep")     { out = AlarmAckMethod::AckRep;    return true; }
    if (low == "ack_rep_ack") { out = AlarmAckMethod::AckRepAck; return true; }
    return false;
}

std::vector<AlarmClassDef> DefaultAlarmClasses()
{
    // Priority/AcknowledgeMethod 逐条取自对侧创建报警配置对象时写入的三档
    //（Error=10/REP_ACK、Warning=30/REP、Info=100/REP）。
    // 唯一的有意偏离：对侧 Archiving 默认关（它的报警存储是另一层可选对象，要用户自己
    // 挂）；我方只有一档 boot 里的报警历史，而"历史跨重启还在"是上一条批立下的行为，
    // 内建档默认关掉它等于让那条功能看起来坏了。要不再归档，用户在类表里关。
    return {
        AlarmClassDef{"Error", 10, true, AlarmAckMethod::RepAck},
        AlarmClassDef{"Warning", 30, true, AlarmAckMethod::Rep},
        AlarmClassDef{"Info", 100, true, AlarmAckMethod::Rep},
    };
}

const std::vector<AlarmClassDef>& EffectiveAlarmClasses(const AlarmConfig& cfg)
{
    static const std::vector<AlarmClassDef> kDefaults = DefaultAlarmClasses();
    return cfg.classes.empty() ? kDefaults : cfg.classes;
}

const AlarmClassDef* FindAlarmClass(const AlarmConfig& cfg, const std::string& name)
{
    const std::string want = LowerAscii(TrimAscii(name));
    if (want.empty()) return nullptr;
    for (const auto& c : EffectiveAlarmClasses(cfg))
        if (LowerAscii(c.name) == want) return &c;
    return nullptr;
}

const AlarmGroupDef* FindAlarmGroup(const AlarmConfig& cfg, const std::string& name)
{
    const std::string want = LowerAscii(TrimAscii(name));
    if (want.empty()) return nullptr;
    for (const auto& g : cfg.groups)
        if (LowerAscii(g.name) == want) return &g;
    return nullptr;
}

// Forward: the bulk-message helper below needs the single-text resolver, which is
// defined a little further down (kept next to FindAlarmTextRow for readability).
std::string LocalizedAlarmText(const AlarmTextList& list, const std::string& id,
                               const std::string& fallback, const std::string& language);

const AlarmTextListObject* FindAlarmTextList(const AlarmConfig& cfg, const std::string& name)
{
    const std::string want = LowerAscii(TrimAscii(name));
    if (want.empty()) return nullptr;
    for (const auto& t : cfg.textLists)
        if (LowerAscii(TrimAscii(t.name)) == want) return &t;
    return nullptr;
}

const AlarmStorageObject* FindAlarmStorage(const AlarmConfig& cfg, const std::string& name)
{
    const std::string want = LowerAscii(TrimAscii(name));
    if (want.empty()) return nullptr;
    for (const auto& s : cfg.storages)
        if (LowerAscii(TrimAscii(s.name)) == want) return &s;
    return nullptr;
}

const AlarmTextList* EffectiveGroupTextList(const AlarmConfig& cfg, const AlarmGroupDef& g)
{
    const std::string ref = TrimAscii(g.textListName);
    if (ref.empty()) return &g.textList;
    const AlarmTextListObject* obj = FindAlarmTextList(cfg, ref);
    // ValidateAlarms refuses a dangling reference at load time; a hand-built config that
    // still has one gets no list rather than somebody else's (silently borrowing another
    // group's messages is worse than showing the fallback text).
    return obj == nullptr ? nullptr : &obj->list;
}

const AlarmStorageConfig& EffectiveGroupStorage(const AlarmConfig& cfg, const AlarmGroupDef& g,
                                                std::string* objectName)
{
    const std::string ref = TrimAscii(g.storageName);
    if (objectName != nullptr) *objectName = ref.empty() ? std::string() : ref;
    if (ref.empty()) return cfg.storage;
    const AlarmStorageObject* obj = FindAlarmStorage(cfg, ref);
    return obj == nullptr ? cfg.storage : obj->config;
}

std::vector<std::string> AlarmStorageNames(const AlarmConfig& cfg)
{
    std::vector<std::string> out;
    for (const auto& g : cfg.groups) {
        const std::string ref = TrimAscii(g.storageName);
        if (ref.empty()) continue;
        bool seen = false;
        for (const auto& n : out)
            if (LowerAscii(n) == LowerAscii(ref)) { seen = true; break; }
        if (!seen) out.push_back(ref);
    }
    return out;
}

std::string AdditionalAlarmMessageId(const std::string& alarmName, int n)
{
    return "##" + TrimAscii(alarmName) + "##_" + std::to_string(n);
}

std::vector<std::string> AdditionalAlarmMessageIds(const AlarmTextList& list,
                                                   const std::string& alarmName)
{
    std::vector<std::string> ids;
    for (int n = 1;; ++n) {
        const std::string id = AdditionalAlarmMessageId(alarmName, n);
        if (FindAlarmTextRow(list, id) == nullptr) break;   // first gap ends the run
        ids.push_back(id);
    }
    return ids;
}

std::vector<std::string> LocalizedAlarmMessages(const AlarmTextList& list,
                                                const std::string& alarmName,
                                                const std::string& fallback,
                                                const std::string& language)
{
    std::vector<std::string> out;
    out.push_back(LocalizedAlarmText(list, alarmName, fallback, language));
    for (const std::string& id : AdditionalAlarmMessageIds(list, alarmName))
        out.push_back(LocalizedAlarmText(list, id, std::string(), language));
    return out;
}

const AlarmTextListRow* FindAlarmTextRow(const AlarmTextList& list, const std::string& id)
{
    const std::string want = LowerAscii(TrimAscii(id));
    if (want.empty()) return nullptr;
    for (const auto& r : list.rows)
        if (LowerAscii(TrimAscii(r.id)) == want) return &r;
    return nullptr;
}

std::string LocalizedAlarmText(const AlarmTextList& list, const std::string& id,
                               const std::string& fallback, const std::string& language)
{
    const auto* row = FindAlarmTextRow(list, id);
    if (row == nullptr || TrimAscii(row->text).empty())
        return TrimAscii(fallback).empty() ? TrimAscii(id) : fallback;
    const std::string lang = TrimAscii(language);
    if (lang.empty() ||
        LowerAscii(lang) == LowerAscii(TrimAscii(list.defaultLanguage)))
        return row->text;
    for (std::size_t i = 0; i < list.languages.size(); ++i) {
        if (LowerAscii(TrimAscii(list.languages[i])) != LowerAscii(lang)) continue;
        if (i < row->texts.size() && !TrimAscii(row->texts[i]).empty())
            return row->texts[i];
        return row->text;
    }
    // 请求的语言不在这个文本列表里：回落缺省文本，不要拿另一种语言顶替。
    return row->text;
}

bool ValidateAlarmTextList(const AlarmTextList& list, std::string& err)
{
    err.clear();
    if (list.IsDefault()) return true;
    const std::string def = TrimAscii(list.defaultLanguage);
    if (def.empty()) {
        err = "文本列表缺少缺省语言";
        return false;
    }
    std::vector<std::string> seen;
    seen.push_back(LowerAscii(def));
    for (std::size_t i = 0; i < list.languages.size(); ++i) {
        const std::string lang = TrimAscii(list.languages[i]);
        if (lang.empty()) {
            err = "第 " + std::to_string(i + 1) + " 个附加语言为空";
            return false;
        }
        const std::string low = LowerAscii(lang);
        for (const auto& s : seen) {
            if (s == low) {
                err = "文本列表的语言「" + lang + "」重复了（与缺省语言也算重复）";
                return false;
            }
        }
        seen.push_back(low);
    }
    for (std::size_t i = 0; i < list.rows.size(); ++i) {
        const AlarmTextListRow& r = list.rows[i];
        const std::string id = TrimAscii(r.id);
        if (id.empty()) {
            err = "第 " + std::to_string(i + 1) + " 个文本行没有 ID";
            return false;
        }
        for (std::size_t k = 0; k < i; ++k) {
            if (LowerAscii(TrimAscii(list.rows[k].id)) == LowerAscii(id)) {
                err = "文本行 ID「" + id + "」重复了";
                return false;
            }
        }
        if (r.texts.size() != list.languages.size()) {
            err = "文本行「" + id + "」的译文列数与语言数不一致";
            return false;
        }
    }
    return true;
}

std::vector<AlarmDef> AlarmConfig::FlatAlarms() const
{
    // 未分组在前：老工程的行序（以及"第 N 条报警"这种位置提示）因此保持不变
    std::vector<AlarmDef> out = ungrouped;
    for (const auto& g : groups)
        out.insert(out.end(), g.alarms.begin(), g.alarms.end());
    return out;
}

std::vector<std::string> AlarmConfig::FlatGroups() const
{
    std::vector<std::string> out(ungrouped.size());
    for (const auto& g : groups) out.insert(out.end(), g.alarms.size(), g.name);
    return out;
}

// 类名/组名都要能当标识符用（对侧 `IsValidObjectName` 用的就是 `^[a-zA-Z0-9_]*$`）：
// 组名同时是可视化元素过滤串里的一项，类名是报警行上的引用键。
bool IsAlarmObjectName(const std::string& s)
{
    if (s.empty()) return false;
    for (unsigned char ch : s) {
        if (!std::isalnum(ch) && ch != '_') return false;
    }
    return true;
}

const char* AlarmStorageLimitName(AlarmStorageLimit l)
{
    switch (l) {
        case AlarmStorageLimit::None:  return "none";
        case AlarmStorageLimit::Count: return "count";
        case AlarmStorageLimit::Size:  return "size";
    }
    return "count";
}

bool AlarmStorageLimitFromName(const std::string& s, AlarmStorageLimit& out)
{
    const std::string low = LowerAscii(TrimAscii(s));
    if (low == "none")  { out = AlarmStorageLimit::None;  return true; }
    if (low == "count") { out = AlarmStorageLimit::Count; return true; }
    if (low == "size")  { out = AlarmStorageLimit::Size;  return true; }
    return false;
}

// 对侧的大小→条数：先扣 192 KB 固定开销，剩下的按 32 KB 一块、一块 364 条
//（[AO]DatabaseFileAlarmStorageSTCodeGenerator.cs:98-116 的算术照搬，含"不足一块
// 就当作最小值"那一支）。预算不足 224 KB 时返回 0，由校验层报"最小 224 KB"。
std::size_t AlarmRecordsFromKilobytes(unsigned long long sizeKb)
{
    constexpr unsigned long long kBaseBytes = 196608;    // 192 KB
    constexpr unsigned long long kBlockBytes = 32768;    // 32 KB
    constexpr unsigned long long kRecordsPerBlock = 364;
    constexpr unsigned long long kMinBytes = 229376;     // 224 KB（对侧的报错下限）
    if (sizeKb > (1ull << 40)) return 0;   // 防溢出：超出 1 TB 的预算不当回事
    const unsigned long long bytes = sizeKb * 1024ull;
    if (bytes < kMinBytes) return 0;
    if (bytes <= kBaseBytes) return kRecordsPerBlock;    // 对侧此支走"最小值"路径
    const unsigned long long blocks = (bytes - kBaseBytes) / kBlockBytes;
    if (blocks == 0) return kRecordsPerBlock;
    return static_cast<std::size_t>(blocks * kRecordsPerBlock);
}

std::size_t AlarmStorageRecords(const AlarmStorageConfig& c, std::size_t hardCap)
{
    switch (c.limit) {
        case AlarmStorageLimit::None:
            return hardCap;         // 对侧"无限制"，我方按硬顶收（有意分歧）
        case AlarmStorageLimit::Size: {
            const std::size_t n = AlarmRecordsFromKilobytes(c.sizeKb);
            return n == 0 ? hardCap : (n < hardCap ? n : hardCap);
        }
        case AlarmStorageLimit::Count:
            break;
    }
    if (c.count == 0) return 1;     // 对侧 <1 是编译错误，这里不该被静默放大
    const unsigned long long n = c.count > hardCap ? hardCap : c.count;
    return static_cast<std::size_t>(n);
}

bool ValidateAlarmStorage(const AlarmStorageConfig& c, std::string& err)
{
    err.clear();
    if (!c.subdirectory.empty()) {
        const std::string sub = TrimAscii(c.subdirectory);
        if (sub.find('\0') != std::string::npos || sub.find(':') != std::string::npos ||
            (!sub.empty() && (sub[0] == '/' || sub[0] == '\\'))) {
            err = "报警存储子目录必须为相对路径，不能使用绝对路径或盘符";
            return false;
        }
        std::size_t pos = 0;
        while (pos < sub.size()) {
            std::size_t sep = sub.find_first_of("/\\", pos);
            if (sep == std::string::npos) sep = sub.size();
            const std::string seg = sub.substr(pos, sep - pos);
            if (seg == "..") {
                err = "报警存储子目录不能包含上级目录引用（..）";
                return false;
            }
            pos = sep + 1;
        }
    }
    switch (c.limit) {
        case AlarmStorageLimit::None:
            return true;
        case AlarmStorageLimit::Size:
            if (AlarmRecordsFromKilobytes(c.sizeKb) == 0) {
                err = "报警存储按大小限制时至少要 224 KB（对侧同一条下限）";
                return false;
            }
            return true;
        case AlarmStorageLimit::Count:
            break;
    }
    if (c.count < 1 || c.count > kAlarmStorageHardCap) {
        err = "报警存储条数必须在 1.." + std::to_string(kAlarmStorageHardCap) +
              "（对侧只要求 >=1，更大的值我方运行期内存按硬顶收）";
        return false;
    }
    return true;
}

bool ValidateAlarms(const AlarmConfig& cfg, std::string& err)
{
    err.clear();
    if (!ValidateAlarmStorage(cfg.storage, err)) return false;
    const auto& classes = EffectiveAlarmClasses(cfg);
    for (size_t i = 0; i < classes.size(); ++i) {
        const std::string cname = TrimAscii(classes[i].name);
        const std::string where = "第 " + std::to_string(i + 1) + " 个报警类";
        if (cname.empty()) {
            err = where + "没有名字";
            return false;
        }
        // 类名要能当标识符用（对侧同规则：^[a-zA-Z0-9_]*$）—— 它同时是生成代码里的键。
        if (!IsAlarmObjectName(cname)) {
            err = "报警类名「" + cname + "」只能用字母、数字和下划线";
            return false;
        }
        for (size_t k = 0; k < i; ++k) {
            if (LowerAscii(TrimAscii(classes[k].name)) == LowerAscii(cname)) {
                err = "报警类「" + cname + "」重了（类名在工程内唯一）";
                return false;
            }
        }
        if (classes[i].priority < 0 || classes[i].priority > 255) {
            err = "报警类「" + cname + "」的优先级必须在 0..255";
            return false;
        }
        const std::string ackGrp = TrimAscii(classes[i].minAckGroup);
        if (!ackGrp.empty() && FindGroup(ackGrp) == nullptr) {
            err = "报警类「" + cname + "」的确认权限组「" + ackGrp + "」无效";
            return false;
        }
        for (size_t di = 0; di < classes[i].displayOptions.size(); ++di) {
            const auto& d = classes[i].displayOptions[di];
            const std::string st = LowerAscii(TrimAscii(d.state));
            if (st != "normal" && st != "active" && st != "waiting" && st != "acknowledged") {
                err = "报警类「" + cname + "」第 " + std::to_string(di + 1) +
                      " 条显示选项的状态「" + d.state + "」无效";
                return false;
            }
            if (d.fontSize < 0) {
                err = "报警类「" + cname + "」第 " + std::to_string(di + 1) +
                      " 条显示选项的字号不能为负";
                return false;
            }
        }
        for (size_t ni = 0; ni < classes[i].notificationActions.size(); ++ni) {
            const auto& na = classes[i].notificationActions[ni];
            const std::string tp = LowerAscii(TrimAscii(na.type));
            if (tp != "variable" && tp != "message" && tp != "call" && tp != "execute") {
                err = "报警类「" + cname + "」第 " + std::to_string(ni + 1) +
                      " 条通知动作的类型「" + na.type + "」无效";
                return false;
            }
            // 对侧的 execute 是"执行外部程序"（ExecuteNotifiable），我方运行时不跑进程：
            // 放进来只会在现场变成一条不会执行的配置。宁可装载期点名拒绝。
            if (tp == "execute") {
                err = "报警类「" + cname + "」第 " + std::to_string(ni + 1) +
                      " 条通知动作的类型「execute」尚未实现（当前只支持 variable/message/call）";
                return false;
            }
            if (TrimAscii(na.target).empty()) {
                err = "报警类「" + cname + "」第 " + std::to_string(ni + 1) +
                      " 条通知动作缺少目标";
                return false;
            }
            for (const auto& tr : na.transitions) {
                const std::string tl = LowerAscii(TrimAscii(tr));
                if (tl != "raised" && tl != "cleared" && tl != "ack" &&
                    tl != "confirm" && tl != "autoack") {
                    err = "报警类「" + cname + "」第 " + std::to_string(ni + 1) +
                          " 条通知动作的转换「" + tr + "」无效";
                    return false;
                }
            }
            const std::string naDeact = TrimAscii(na.deactivation);
            if (!naDeact.empty()) {
                std::string why;
                if (!expreval::Validate(naDeact, why)) {
                    err = "报警类「" + cname + "」第 " + std::to_string(ni + 1) +
                          " 条通知动作的抑制表达式: " + why;
                    return false;
                }
            }
        }
    }
    // Shared objects are validated before the groups that reference them: a group's
    // reference must resolve, and an object that no group uses is still a project object
    // (it is saved and editable), so its own shape has to be right too.
    for (size_t i = 0; i < cfg.textLists.size(); ++i) {
        const std::string name = TrimAscii(cfg.textLists[i].name);
        if (name.empty()) {
            err = "第 " + std::to_string(i + 1) + " 个文本列表没有名字";
            return false;
        }
        if (!IsAlarmObjectName(name)) {
            err = "文本列表名「" + name + "」只能用字母、数字和下划线";
            return false;
        }
        for (size_t k = 0; k < i; ++k) {
            if (LowerAscii(TrimAscii(cfg.textLists[k].name)) == LowerAscii(name)) {
                err = "文本列表「" + name + "」重了（名字在工程内唯一）";
                return false;
            }
        }
        std::string why;
        if (!ValidateAlarmTextList(cfg.textLists[i].list, why)) {
            err = "文本列表「" + name + "」: " + why;
            return false;
        }
    }
    for (size_t i = 0; i < cfg.storages.size(); ++i) {
        const std::string name = TrimAscii(cfg.storages[i].name);
        if (name.empty()) {
            err = "第 " + std::to_string(i + 1) + " 个报警存储没有名字";
            return false;
        }
        if (!IsAlarmObjectName(name)) {
            err = "报警存储名「" + name + "」只能用字母、数字和下划线";
            return false;
        }
        for (size_t k = 0; k < i; ++k) {
            if (LowerAscii(TrimAscii(cfg.storages[k].name)) == LowerAscii(name)) {
                err = "报警存储「" + name + "」重了（名字在工程内唯一）";
                return false;
            }
        }
        std::string why;
        if (!ValidateAlarmStorage(cfg.storages[i].config, why)) {
            err = "报警存储「" + name + "」: " + why;
            return false;
        }
    }
    for (size_t i = 0; i < cfg.groups.size(); ++i) {
        const std::string gname = TrimAscii(cfg.groups[i].name);
        const std::string where = "第 " + std::to_string(i + 1) + " 个报警组";
        if (gname.empty()) {
            err = where + "没有名字";
            return false;
        }
        // 组名会进可视化元素的过滤串（对侧是逗号分隔的名字列表或 __All），
        // 所以同样不能带逗号/空格这类字符。
        if (!IsAlarmObjectName(gname)) {
            err = "报警组名「" + gname + "」只能用字母、数字和下划线";
            return false;
        }
        if (LowerAscii(gname) == "__all") {
            err = "报警组名不能叫 __All（对侧用它表示「所有组」这个过滤值）";
            return false;
        }
        for (size_t k = 0; k < i; ++k) {
            if (LowerAscii(TrimAscii(cfg.groups[k].name)) == LowerAscii(gname)) {
                err = "报警组「" + gname + "」重了（组名在工程内唯一）";
                return false;
            }
        }
        // 组级抑制表达式：装载期只查语法（变量是否存在要等运行期变量表）。
        const std::string gexpr = TrimAscii(cfg.groups[i].deactivation);
        if (!gexpr.empty()) {
            std::string why;
            if (!expreval::Validate(gexpr, why)) {
                err = "报警组「" + gname + "」的抑制表达式: " + why;
                return false;
            }
        }
        {
            std::string why;
            if (!ValidateAlarmTextList(cfg.groups[i].textList, why)) {
                err = "报警组「" + gname + "」的文本列表: " + why;
                return false;
            }
        }
        // A group either embeds a list or references a shared one. Keeping both would
        // leave "which one is real" unanswered, so the load refuses instead of picking.
        const std::string tref = TrimAscii(cfg.groups[i].textListName);
        if (!tref.empty()) {
            if (!cfg.groups[i].textList.IsDefault()) {
                err = "报警组「" + gname + "」同时内嵌文本列表并引用「" + tref +
                      "」（只能选一种）";
                return false;
            }
            if (FindAlarmTextList(cfg, tref) == nullptr) {
                err = "报警组「" + gname + "」引用了不存在的文本列表「" + tref + "」";
                return false;
            }
        }
        const std::string sref = TrimAscii(cfg.groups[i].storageName);
        if (!sref.empty() && FindAlarmStorage(cfg, sref) == nullptr) {
            err = "报警组「" + gname + "」引用了不存在的报警存储「" + sref + "」";
            return false;
        }
    }
    // 报警行按容器走：组里的行按"组「G」第 n 条"定位，未分组的仍是"第 n 条报警"。
    // 归属本身不用再校验（容器结构已经保证了），校验的是名字、变量、类与数值。
    const auto rows = cfg.FlatAlarms();
    const auto rowGroups = cfg.FlatGroups();
    for (size_t i = 0; i < rows.size(); ++i) {
        const AlarmDef& a = rows[i];
        const std::string name = TrimAscii(a.name);
        const std::string where =
            rowGroups[i].empty()
                ? "第 " + std::to_string(i + 1) + " 条报警"
                : "组「" + rowGroups[i] + "」的第 " + std::to_string(i + 1) + " 条报警";
        if (name.empty()) {
            err = where + "没有名字";
            return false;
        }
        for (size_t k = 0; k < i; ++k) {
            if (LowerAscii(TrimAscii(rows[k].name)) == LowerAscii(name)) {
                err = "报警名「" + name + "」重了（报警名在工程内唯一）";
                return false;
            }
        }
        const std::string varExpr = TrimAscii(a.var);
        if (varExpr.empty() && a.kind != AlarmKind::Event) {
            err = "报警「" + name + "」没有监视变量或表达式";
            return false;
        }
        if (!varExpr.empty()) {
            // 简单变量名直接放行（含数组/成员点号）；含运算符/空白/括号则走 IEC 表达式校验
            bool hasExprChars = false;
            for (unsigned char ch : varExpr) {
                if (std::isspace(ch) || ch == '(' || ch == ')' || ch == '+' || ch == '-' ||
                    ch == '*' || ch == '/' || ch == '=' || ch == '<' || ch == '>' ||
                    ch == '&' || ch == '|') {
                    hasExprChars = true;
                    break;
                }
            }
            if (hasExprChars) {
                std::string why;
                if (!expreval::Validate(varExpr, why)) {
                    err = "报警「" + name + "」的条件表达式: " + why;
                    return false;
                }
            }
        }
        // 类必须存在：确认方式与归档都挂在类上，引用悬空的报警没法判定"要不要人确认"，
        // 静默按默认档处理会得到一条与配置不符的行为（对侧同样是编译期错误）。
        if (FindAlarmClass(cfg, a.className) == nullptr) {
            err = "报警「" + name + "」引用了不存在的报警类「" + a.className + "」";
            return false;
        }
        if (!std::isfinite(a.limit)) {
            err = "报警「" + name + "」的阈值不是有限数值";
            return false;
        }
        if (!std::isfinite(a.limitHigh)) {
            err = "报警「" + name + "」的上限阈值不是有限数值";
            return false;
        }
        if ((a.kind == AlarmKind::InArea || a.kind == AlarmKind::OutOfArea) &&
            a.limit > a.limitHigh) {
            err = "报警「" + name + "」的下限阈值不能大于上限阈值";
            return false;
        }
        const std::string lop = TrimAscii(a.limitOp);
        if (!lop.empty() && lop != ">" && lop != ">=" && lop != "<" && lop != "<=") {
            err = "报警「" + name + "」的比较运算符「" + lop + "」无效";
            return false;
        }
        const std::string hop = TrimAscii(a.limitHighOp);
        if (!hop.empty() && hop != ">" && hop != ">=" && hop != "<" && hop != "<=") {
            err = "报警「" + name + "」的上限比较运算符「" + hop + "」无效";
            return false;
        }
        if (!std::isfinite(a.deadband) || a.deadband < 0.0) {
            err = "报警「" + name + "」的复位回差必须 >= 0";
            return false;
        }
        if (a.delayMs < 0 || a.delayMs > 3600000) {
            err = "报警「" + name + "」的延时必须在 0..3600000 ms";
            return false;
        }
        if (a.minPendingTimeMs < 0 || a.minPendingTimeMs > 3600000) {
            err = "报警「" + name + "」的最短待决时间必须在 0..3600000 ms";
            return false;
        }
        if (a.latchVars.size() > 16) {
            err = "报警「" + name + "」的锁存变量不能超过 16 个";
            return false;
        }
        for (size_t li = 0; li < a.latchVars.size(); ++li) {
            if (TrimAscii(a.latchVars[li]).empty()) {
                err = "报警「" + name + "」第 " + std::to_string(li + 1) + " 个锁存变量名为空";
                return false;
            }
        }
        // 行级抑制表达式：与组级同一份语法校验（求值在运行期，见 AlarmEngine）。
        const std::string dexpr = TrimAscii(a.deactivation);
        if (!dexpr.empty()) {
            std::string why;
            if (!expreval::Validate(dexpr, why)) {
                err = "报警「" + name + "」的抑制表达式: " + why;
                return false;
            }
        }
        // 上级报警：必须存在、不能指自己。对侧存的是同组内的报警 ID（找不到时编辑器
        // 报 "Alarm with ID {0} not found"），我方报警名全工程唯一，所以按名引用。
        const std::string parent = TrimAscii(a.higherPrioName);
        if (!parent.empty()) {
            if (LowerAscii(parent) == LowerAscii(name)) {
                err = "报警「" + name + "」把自己设成了上级报警";
                return false;
            }
            bool found = false;
            for (const auto& o : rows) {
                if (LowerAscii(TrimAscii(o.name)) == LowerAscii(parent)) { found = true; break; }
            }
            if (!found) {
                err = "报警「" + name + "」的上级报警「" + parent + "」不存在";
                return false;
            }
        }
    }
    // 成环的互相自动确认没有定义好的行为（A 活动⇒确认 B，B 活动⇒确认 A），
    // 而对侧靠"组内 ID + 优先级"表达的是单向关系。这一条是我方加的守卫。
    {
        auto parentOf = [&rows](const std::string& nm) {
            const std::string want = LowerAscii(TrimAscii(nm));
            for (const auto& a : rows)
                if (LowerAscii(TrimAscii(a.name)) == want) return TrimAscii(a.higherPrioName);
            return std::string();
        };
        for (const auto& a : rows) {
            std::vector<std::string> seen;
            std::string cur = TrimAscii(a.higherPrioName);
            while (!cur.empty()) {
                if (LowerAscii(cur) == LowerAscii(TrimAscii(a.name))) {
                    err = "报警「" + TrimAscii(a.name) + "」的上级报警链成了环";
                    return false;
                }
                bool dup = false;
                for (const auto& s : seen)
                    if (LowerAscii(s) == LowerAscii(cur)) dup = true;
                if (dup) break;
                seen.push_back(cur);
                cur = parentOf(cur);
            }
        }
    }
    return true;
}

int FindRecipeGroupIndex(const RecipeConfig& cfg, const std::string& name)
{
    const std::string want = LowerAscii(TrimAscii(name));
    for (size_t i = 0; i < cfg.groups.size(); ++i)
        if (LowerAscii(TrimAscii(cfg.groups[i].name)) == want) return int(i);
    return -1;
}

int FindRecipeIndex(const RecipeGroup& group, const std::string& name)
{
    const std::string want = LowerAscii(TrimAscii(name));
    for (size_t i = 0; i < group.recipes.size(); ++i)
        if (LowerAscii(TrimAscii(group.recipes[i].name)) == want) return int(i);
    return -1;
}

int FindRecipeParamIndex(const RecipeGroup& group, const std::string& var)
{
    const std::string want = LowerAscii(TrimAscii(var));
    for (size_t i = 0; i < group.params.size(); ++i)
        if (LowerAscii(TrimAscii(group.params[i].var)) == want) return int(i);
    return -1;
}

namespace {

// Strict decimal/exponent parser for recipe bounds. It intentionally rejects hex,
// nan/inf and locale-dependent separators: these bounds are metadata used only for
// numeric range checks, and a typo must be named at load/edit time instead of silently
// becoming "no bound".
bool ParseRecipeNumber(const std::string& text, double& out)
{
    const std::string t = TrimAscii(text);
    if (t.empty()) return false;
    std::size_t i = 0;
    if (t[i] == '+' || t[i] == '-') ++i;
    bool digits = false;
    while (i < t.size() && std::isdigit(static_cast<unsigned char>(t[i]))) {
        digits = true;
        ++i;
    }
    if (i < t.size() && t[i] == '.') {
        ++i;
        while (i < t.size() && std::isdigit(static_cast<unsigned char>(t[i]))) {
            digits = true;
            ++i;
        }
    }
    if (!digits) return false;
    if (i < t.size() && (t[i] == 'e' || t[i] == 'E')) {
        ++i;
        if (i < t.size() && (t[i] == '+' || t[i] == '-')) ++i;
        bool expDigits = false;
        while (i < t.size() && std::isdigit(static_cast<unsigned char>(t[i]))) {
            expDigits = true;
            ++i;
        }
        if (!expDigits) return false;
    }
    if (i != t.size()) return false;
    const char* begin = t.data();
    if (t[0] == '+') ++begin;   // from_chars does not accept a leading '+'
    double value = 0.0;
    const auto result = std::from_chars(begin, t.data() + t.size(), value);
    if (result.ec != std::errc() || result.ptr != t.data() + t.size() ||
        !std::isfinite(value))
        return false;
    out = value;
    return true;
}

// Group body = parameters + recipes, without the group name: CSV import has no group
// name to check yet, but the rest of the rules are identical.
bool ValidateRecipeGroupBody(const RecipeGroup& group, std::string& err)
{
    const std::string label =
        group.name.empty() ? std::string("这个配方组")
                           : "配方组「" + TrimAscii(group.name) + "」";
    for (size_t p = 0; p < group.params.size(); ++p) {
        const std::string var = TrimAscii(group.params[p].var);
        if (var.empty()) {
            err = label + "的第 " + std::to_string(p + 1) + " 个参数没有变量名";
            return false;
        }
        for (size_t k = 0; k < p; ++k) {
            if (LowerAscii(TrimAscii(group.params[k].var)) == LowerAscii(var)) {
                err = label + "里的参数「" + var + "」出现了两次";
                return false;
            }
        }
        const std::string minText = TrimAscii(group.params[p].min);
        const std::string maxText = TrimAscii(group.params[p].max);
        double minValue = 0.0;
        double maxValue = 0.0;
        const bool hasMin = !minText.empty();
        const bool hasMax = !maxText.empty();
        if (hasMin && !ParseRecipeNumber(minText, minValue)) {
            err = label + "的参数「" + var + "」的最小值「" + minText + "」不是数字";
            return false;
        }
        if (hasMax && !ParseRecipeNumber(maxText, maxValue)) {
            err = label + "的参数「" + var + "」的最大值「" + maxText + "」不是数字";
            return false;
        }
        if (hasMin && hasMax && minValue > maxValue) {
            err = label + "的参数「" + var + "」的最小值大于最大值";
            return false;
        }
    }
    for (size_t i = 0; i < group.recipes.size(); ++i) {
        const RecipeDef& r = group.recipes[i];
        const std::string name = TrimAscii(r.name);
        if (name.empty()) {
            err = label + "的第 " + std::to_string(i + 1) + " 个配方没有名字";
            return false;
        }
        for (size_t k = 0; k < i; ++k) {
            if (LowerAscii(TrimAscii(group.recipes[k].name)) == LowerAscii(name)) {
                err = label + "里的配方名「" + name + "」重了（同一组内唯一）";
                return false;
            }
        }
        for (size_t v = 0; v < r.values.size(); ++v) {
            const std::string var = TrimAscii(r.values[v].var);
            if (var.empty()) {
                err = "配方「" + name + "」的第 " + std::to_string(v + 1) +
                      " 行没有变量名";
                return false;
            }
            if (FindRecipeParamIndex(group, var) < 0) {
                err = "配方「" + name + "」的变量「" + var +
                      "」不在本组参数表里";
                return false;
            }
            for (size_t k = 0; k < v; ++k) {
                if (LowerAscii(TrimAscii(r.values[k].var)) == LowerAscii(var)) {
                    err = "配方「" + name + "」里变量「" + var + "」出现了两次";
                    return false;
                }
            }
            if (TrimAscii(r.values[v].value).empty()) {
                err = "配方「" + name + "」的变量「" + var + "」没有值";
                return false;
            }
        }
    }
    return true;
}

}  // namespace

bool ValidateRecipeGroup(const RecipeGroup& group, std::string& err)
{
    err.clear();
    if (TrimAscii(group.name).empty()) {
        err = "配方组没有名字";
        return false;
    }
    return ValidateRecipeGroupBody(group, err);
}

bool ValidateRecipes(const RecipeConfig& cfg, std::string& err)
{
    err.clear();
    for (size_t i = 0; i < cfg.groups.size(); ++i) {
        const RecipeGroup& g = cfg.groups[i];
        const std::string name = TrimAscii(g.name);
        if (name.empty()) {
            err = "第 " + std::to_string(i + 1) + " 个配方组没有名字";
            return false;
        }
        for (size_t k = 0; k < i; ++k) {
            if (LowerAscii(TrimAscii(cfg.groups[k].name)) == LowerAscii(name)) {
                err = "配方组名「" + name + "」重了（配方组名在工程内唯一）";
                return false;
            }
        }
        if (!ValidateRecipeGroupBody(g, err)) return false;
    }
    if (!cfg.activeGroup.empty()) {
        const int at = FindRecipeGroupIndex(cfg, cfg.activeGroup);
        if (at < 0) {
            // Dangling selections are stale pointers, not a broken table: the
            // loader clears them with a warning (see LoadFromString).
            err = "当前配方组「" + cfg.activeGroup + "」不在配方组表里";
            return false;
        }
        if (!cfg.active.empty() &&
            FindRecipeIndex(cfg.groups[std::size_t(at)], cfg.active) < 0) {
            err = "当前配方「" + cfg.active + "」不在配方组「" + cfg.activeGroup + "」里";
            return false;
        }
    } else if (!cfg.active.empty()) {
        err = "有当前配方「" + cfg.active + "」但没有当前配方组";
        return false;
    }
    return true;
}

bool AddRecipeParam(RecipeGroup& group, RecipeParam param, std::string& err)
{
    err.clear();
    param.var = TrimAscii(param.var);
    param.comment = TrimAscii(param.comment);
    param.min = TrimAscii(param.min);
    param.max = TrimAscii(param.max);
    if (param.var.empty()) {
        err = "参数变量名不能为空";
        return false;
    }
    if (FindRecipeParamIndex(group, param.var) >= 0) {
        err = "参数「" + param.var + "」已经在本组里";
        return false;
    }
    group.params.push_back(std::move(param));
    return true;
}

bool RenameRecipeParam(RecipeGroup& group, const std::string& oldVar,
                       const std::string& newVar, std::string& err)
{
    err.clear();
    const int at = FindRecipeParamIndex(group, oldVar);
    if (at < 0) {
        err = "参数「" + TrimAscii(oldVar) + "」不在本组里";
        return false;
    }
    const std::string name = TrimAscii(newVar);
    if (name.empty()) {
        err = "参数变量名不能为空";
        return false;
    }
    const int clash = FindRecipeParamIndex(group, name);
    if (clash >= 0 && clash != at) {
        err = "参数「" + name + "」已经在本组里";
        return false;
    }
    const std::string oldName = group.params[std::size_t(at)].var;
    group.params[std::size_t(at)].var = name;
    for (RecipeDef& r : group.recipes) {
        for (RecipeValue& v : r.values) {
            if (LowerAscii(TrimAscii(v.var)) == LowerAscii(TrimAscii(oldName)))
                v.var = name;
        }
    }
    return true;
}

bool RemoveRecipeParam(RecipeGroup& group, const std::string& var)
{
    const int at = FindRecipeParamIndex(group, var);
    if (at < 0) return false;
    const std::string old = TrimAscii(group.params[std::size_t(at)].var);
    group.params.erase(group.params.begin() + at);
    for (RecipeDef& r : group.recipes) {
        r.values.erase(
            std::remove_if(r.values.begin(), r.values.end(),
                           [&](const RecipeValue& v) {
                               return LowerAscii(TrimAscii(v.var)) == LowerAscii(old);
                           }),
            r.values.end());
    }
    return true;
}

std::string RecipeRangePolicyName(RecipeRangePolicy policy)
{
    switch (policy) {
    case RecipeRangePolicy::ClampToLimit:
        return "clampToLimit";
    case RecipeRangePolicy::BlockWrite:
        return "blockWrite";
    case RecipeRangePolicy::WriteAsIs:
        break;
    }
    return "writeAsIs";
}

bool RecipeRangePolicyFromName(const std::string& name, RecipeRangePolicy& out)
{
    const std::string low = LowerAscii(TrimAscii(name));
    if (low == "writeasis") {
        out = RecipeRangePolicy::WriteAsIs;
        return true;
    }
    if (low == "clamptolimit") {
        out = RecipeRangePolicy::ClampToLimit;
        return true;
    }
    if (low == "blockwrite") {
        out = RecipeRangePolicy::BlockWrite;
        return true;
    }
    return false;
}

RecipeRangeResult ApplyRecipeRangePolicy(const RecipeGroup& group, const RecipeDef& recipe,
                                         RecipeRangePolicy policy)
{
    RecipeRangeResult result;
    result.values = recipe.values;
    if (policy == RecipeRangePolicy::WriteAsIs) return result;
    for (RecipeValue& value : result.values) {
        const int at = FindRecipeParamIndex(group, value.var);
        if (at < 0) continue;
        const RecipeParam& param = group.params[std::size_t(at)];
        const std::string minText = TrimAscii(param.min);
        const std::string maxText = TrimAscii(param.max);
        if (minText.empty() && maxText.empty()) continue;
        double current = 0.0;
        // BOOL/string values have no numeric range to compare; the normal SetVars
        // parse below still rejects strings, and BOOL is left untouched by a numeric
        // min/max (the definition has no type field to decide otherwise).
        if (!ParseRecipeNumber(value.value, current)) continue;
        double minValue = 0.0;
        double maxValue = 0.0;
        const bool hasMin = !minText.empty() && ParseRecipeNumber(minText, minValue);
        const bool hasMax = !maxText.empty() && ParseRecipeNumber(maxText, maxValue);
        const bool below = hasMin && current < minValue;
        const bool above = hasMax && current > maxValue;
        if (!below && !above) continue;
        if (policy == RecipeRangePolicy::BlockWrite) {
            result.ok = false;
            result.error = "参数「" + TrimAscii(param.var) + "」的值「" +
                           TrimAscii(value.value) + "」超出范围（";
            if (hasMin) result.error += "最小 " + minText;
            if (hasMin && hasMax) result.error += "，";
            if (hasMax) result.error += "最大 " + maxText;
            result.error += "）";
            return result;
        }
        if (below) {
            value.value = minText;
            ++result.clamped;
        } else if (above) {
            value.value = maxText;
            ++result.clamped;
        }
    }
    return result;
}

std::vector<RecipeValue> FilterRecipeValues(const std::vector<RecipeValue>& values,
                                            const std::vector<std::string>& only)
{
    if (only.empty()) return values;
    std::vector<std::string> wanted;
    wanted.reserve(only.size());
    for (const std::string& n : only) wanted.push_back(LowerAscii(TrimAscii(n)));
    std::vector<RecipeValue> out;
    out.reserve(values.size());
    for (const RecipeValue& value : values) {
        const std::string low = LowerAscii(TrimAscii(value.var));
        bool keep = false;
        for (const std::string& n : wanted) {
            if (n == low) {
                keep = true;
                break;
            }
        }
        if (keep) out.push_back(value);
    }
    return out;
}

namespace {

// RFC 4180: a field may be quoted; a doubled quote inside quotes is one quote; a row
// ends at CRLF/LF/CR. A quote in the middle of an unquoted field, or text after the
// closing quote, is an error instead of being silently repaired - a malformed export
// should stop the import rather than turn values into something nobody typed.
bool ParseCsvRows(const std::string& text, std::vector<std::vector<std::string>>& rows,
                  std::string& err)
{
    rows.clear();
    std::size_t i = 0;
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB &&
        static_cast<unsigned char>(text[2]) == 0xBF)
        i = 3;   // UTF-8 BOM (Excel writes it)
    const std::size_t n = text.size();
    std::vector<std::string> row;
    std::string field;
    int line = 1;
    int rowLine = 1;
    bool inQuotes = false;
    bool started = false;
    bool any = false;
    const auto fail = [&](const std::string& why) {
        err = "配方 CSV 第 " + std::to_string(line) + " 行：" + why;
        return false;
    };
    const auto endField = [&] {
        row.push_back(field);
        field.clear();
        started = false;
    };
    while (i < n) {
        const char c = text[i];
        if (inQuotes) {
            if (c == '"') {
                if (i + 1 < n && text[i + 1] == '"') {
                    field += '"';
                    i += 2;
                    continue;
                }
                inQuotes = false;
                ++i;
                if (i < n && text[i] != ',' && text[i] != '\r' && text[i] != '\n')
                    return fail("引号结束后还有多余字符");
                continue;
            }
            if (c == '\r' && i + 1 < n && text[i + 1] == '\n') {   // keep CRLF inside
                field += "\r\n";
                i += 2;
                ++line;
                continue;
            }
            if (c == '\n') ++line;
            field += c;
            ++i;
            continue;
        }
        if (c == '"' && !started) {
            inQuotes = true;
            started = true;
            any = true;
            ++i;
            continue;
        }
        if (c == '"') return fail("引号必须包住整个字段");
        if (c == ',') {
            endField();
            any = true;
            ++i;
            continue;
        }
        if (c == '\r' || c == '\n') {
            endField();
            rows.push_back(row);
            row.clear();
            any = false;
            if (c == '\r' && i + 1 < n && text[i + 1] == '\n') ++i;
            ++i;
            ++line;
            rowLine = line;
            continue;
        }
        field += c;
        started = true;
        any = true;
        ++i;
    }
    if (inQuotes) {
        line = rowLine;
        return fail("引号没有闭合");
    }
    if (any || started || !row.empty()) {
        endField();
        rows.push_back(row);
    }
    return true;
}

void AppendCsvField(std::string& out, const std::string& s)
{
    if (s.find_first_of(",\"\r\n") == std::string::npos) {
        out += s;
        return;
    }
    out += '"';
    for (const char c : s) {
        if (c == '"') out += '"';
        out += c;
    }
    out += '"';
}

}  // namespace

std::string RecipesToCsv(const RecipeGroup& group)
{
    // A group owns one parameter list, so every recipe uses the same columns in the
    // declared parameter order; a parameter the recipe does not set is an empty cell.
    std::vector<std::string> vars;
    vars.reserve(group.params.size());
    for (const RecipeParam& p : group.params) {
        const std::string name = TrimAscii(p.var);
        if (!name.empty()) vars.push_back(name);
    }
    std::string out;
    AppendCsvField(out, "Recipe");
    out += ',';
    AppendCsvField(out, "Comment");
    for (const std::string& v : vars) {
        out += ',';
        AppendCsvField(out, v);
    }
    out += "\r\n";
    for (const RecipeDef& r : group.recipes) {
        AppendCsvField(out, r.name);
        out += ',';
        AppendCsvField(out, r.comment);
        for (const std::string& v : vars) {
            out += ',';
            const std::string low = LowerAscii(v);
            for (const RecipeValue& rv : r.values) {
                if (LowerAscii(TrimAscii(rv.var)) == low) {
                    AppendCsvField(out, rv.value);
                    break;
                }
            }
        }
        out += "\r\n";
    }
    return out;
}

bool RecipesFromCsv(const std::string& text, RecipeGroup& out, std::string& err)
{
    err.clear();
    std::vector<std::vector<std::string>> rows;
    if (!ParseCsvRows(text, rows, err)) return false;
    if (rows.empty()) {
        err = "配方 CSV 是空的";
        return false;
    }
    std::vector<std::string> header;
    header.reserve(rows[0].size());
    for (const std::string& h : rows[0]) header.push_back(TrimAscii(h));
    if (header.empty() || LowerAscii(header[0]) != "recipe") {
        err = "配方 CSV 表头第一列必须是 Recipe";
        if (!header.empty() && !header[0].empty())
            err += "（实际是「" + header[0] + "」）";
        return false;
    }
    const bool hasComment = header.size() >= 2 && LowerAscii(header[1]) == "comment";
    const std::size_t firstVar = hasComment ? 2 : 1;
    std::vector<std::string> vars;
    for (std::size_t c = firstVar; c < header.size(); ++c) {
        const std::string& name = header[c];
        if (name.empty()) {
            err = "配方 CSV 表头第 " + std::to_string(c + 1) + " 列没有变量名";
            return false;
        }
        for (const std::string& v : vars) {
            if (LowerAscii(v) == LowerAscii(name)) {
                err = "配方 CSV 表头里变量「" + name + "」出现了两次";
                return false;
            }
        }
        vars.push_back(name);
    }
    RecipeGroup parsed;
    for (const std::string& v : vars) parsed.params.push_back(RecipeParam{v, ""});
    int dataRow = 0;
    for (std::size_t r = 1; r < rows.size(); ++r) {
        const std::vector<std::string>& row = rows[r];
        bool blank = true;
        for (const std::string& f : row) {
            if (!TrimAscii(f).empty()) {
                blank = false;
                break;
            }
        }
        if (blank) continue;
        ++dataRow;
        RecipeDef def;
        def.name = TrimAscii(row.empty() ? std::string() : row[0]);
        if (def.name.empty()) {
            err = "配方 CSV 数据第 " + std::to_string(dataRow) + " 行没有配方名";
            return false;
        }
        if (hasComment && row.size() > 1) def.comment = TrimAscii(row[1]);
        for (std::size_t c = 0; c < vars.size(); ++c) {
            const std::size_t col = firstVar + c;
            if (col >= row.size()) break;
            const std::string value = TrimAscii(row[col]);
            if (value.empty()) continue;   // empty cell = this recipe leaves it alone
            def.values.push_back({vars[c], value});
        }
        parsed.recipes.push_back(std::move(def));
    }
    if (parsed.recipes.empty()) {
        err = "配方 CSV 里没有配方行";
        return false;
    }
    std::string why;
    if (!ValidateRecipeGroupBody(parsed, why)) {
        err = "配方 CSV：" + why;
        return false;
    }
    out = std::move(parsed);   // a failed import never touches the caller's table
    return true;
}

bool TraceSettings::IsDefault() const
{
    return name == "Trace" && task.empty() && vars.empty() && decimation == 1 &&
           capacity == 1024 && triggerVar.empty() && triggerEdge == "none" &&
           triggerExpr.empty() && triggerLevel == 0.0 && triggerTolerance == 0.0 &&
           triggerHysteresis == 0.0 && preTrigger == 0 && postTrigger == 0 && !repeatTrigger;
}

bool ValidateTraceSettings(const TraceSettings& t, std::string& err)
{
    err.clear();
    const std::string name = TrimAscii(t.name);
    if (name.empty()) {
        err = "Trace 对象名不能为空";
        return false;
    }
    if (name.size() > 64) {
        err = "Trace 对象名最长 64 个字符";
        return false;
    }
    for (unsigned char c : name) {
        if (c < 0x20 || c == 0x7f) {
            err = "Trace 对象名不能含控制字符";
            return false;
        }
    }
    if (t.decimation < 1 || t.decimation > 100000) {
        err = "Trace 抽点间隔必须在 1..100000";
        return false;
    }
    if (t.capacity < 2 || t.capacity > 100000) {
        err = "Trace 容量必须在 2..100000 点";
        return false;
    }
    if (t.preTrigger < 0 || t.preTrigger > 100000) {
        err = "Trace 预触发采样点数必须在 0..100000";
        return false;
    }
    if (t.postTrigger < 0 || t.postTrigger > 100000) {
        err = "Trace 触发后采样点数必须在 0..100000";
        return false;
    }
    if (t.vars.size() > 32) {
        err = "Trace 最多 32 个采样变量";
        return false;
    }
    std::vector<std::string> seen;
    for (std::size_t i = 0; i < t.vars.size(); ++i) {
        const std::string vname = TrimAscii(t.vars[i]);
        if (vname.empty()) {
            err = "Trace 第 " + std::to_string(i + 1) + " 个采样变量没有名字";
            return false;
        }
        const std::string low = LowerAscii(vname);
        for (const std::string& s : seen) {
            if (s == low) {
                err = "Trace 采样变量「" + vname + "」重了";
                return false;
            }
        }
        seen.push_back(low);
    }
    static const char* const kEdges[] = {"none",   "rising", "falling", "change",
                                         "above",  "below",  "equal"};
    const std::string edge = LowerAscii(TrimAscii(t.triggerEdge));
    bool known = false;
    for (const char* e : kEdges) {
        if (edge == e) {
            known = true;
            break;
        }
    }
    if (!known) {
        err = "Trace 触发条件「" + t.triggerEdge +
              "」不认识（none/rising/falling/change/above/below/equal）";
        return false;
    }
    if (TrimAscii(t.triggerVar).empty() && edge != "none") {
        err = "Trace 没有触发变量却指定了触发条件「" + t.triggerEdge + "」";
        return false;
    }
    // Expression and variable trigger are two ways to say the same thing. Keeping both
    // would leave "which one wins" unanswered, so a project that sets both is refused
    // instead of silently preferring one.
    const std::string expr = TrimAscii(t.triggerExpr);
    if (!expr.empty()) {
        if (!TrimAscii(t.triggerVar).empty() || edge != "none") {
            err = "Trace 同时给了触发变量与触发表达式（只能选一种）";
            return false;
        }
        std::string why;
        if (!expreval::Validate(expr, why)) {
            err = "Trace 触发表达式「" + expr + "」无法解析：" + why;
            return false;
        }
    }
    if (!std::isfinite(t.triggerLevel)) {
        err = "Trace 触发阈值必须是有限数值";
        return false;
    }
    if (!std::isfinite(t.triggerTolerance) || t.triggerTolerance < 0.0) {
        err = "Trace 触发容差必须 >= 0";
        return false;
    }
    if (!std::isfinite(t.triggerHysteresis) || t.triggerHysteresis < 0.0) {
        err = "Trace 触发回差必须是 >= 0 的有限数值";
        return false;
    }
    // Hysteresis is a margin next to a threshold. An edge trigger has no threshold and an
    // immediate recording has no condition at all, so a non-zero value there would be a
    // setting that never does anything - refuse it by name instead.
    if (t.triggerHysteresis > 0.0 && expr.empty() && (edge == "none" || edge == "rising" ||
                                                      edge == "falling" || edge == "change")) {
        err = "Trace 触发回差只适用于电平或表达式触发（当前触发条件「" + edge + "」）";
        return false;
    }
    return true;
}

bool ValidateTraces(const std::vector<TraceSettings>& traces,
                    const std::vector<TaskConfig>& tasks, std::string& err)
{
    err.clear();
    if (traces.size() > 32) {
        err = "一个应用最多 32 个 Trace 对象";
        return false;
    }
    std::vector<std::string> names;
    for (std::size_t i = 0; i < traces.size(); ++i) {
        const TraceSettings& t = traces[i];
        std::string why;
        if (!ValidateTraceSettings(t, why)) {
            err = "第 " + std::to_string(i + 1) + " 个 Trace：" + why;
            return false;
        }
        const std::string low = LowerAscii(TrimAscii(t.name));
        for (const std::string& n : names) {
            if (n == low) {
                err = "Trace 对象名「" + TrimAscii(t.name) + "」重了";
                return false;
            }
        }
        names.push_back(low);
        const std::string task = TrimAscii(t.task);
        if (!task.empty()) {
            bool found = false;
            for (const auto& tc : tasks) {
                if (LowerAscii(TrimAscii(tc.name)) == LowerAscii(task)) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                // A typo here would silently fall back to the base cycle, which looks
                // like "the trace records at the wrong rate" - name it at load time.
                err = "Trace「" + TrimAscii(t.name) + "」绑定的任务「" + task +
                      "」不存在";
                return false;
            }
        }
    }
    return true;
}

const TraceSettings* FindTrace(const std::vector<TraceSettings>& traces,
                               const std::string& name)
{
    const std::string low = LowerAscii(TrimAscii(name));
    for (const auto& t : traces)
        if (LowerAscii(TrimAscii(t.name)) == low) return &t;
    return nullptr;
}

const char* HmiElementTypeName(HmiElementType t)
{
    switch (t) {
        case HmiElementType::Label:   return "label";
        case HmiElementType::Lamp:    return "lamp";
        case HmiElementType::Button:  return "button";
        case HmiElementType::Numeric: return "numeric";
        case HmiElementType::Bar:     return "bar";
        case HmiElementType::AlarmTable:  return "alarmTable";
        case HmiElementType::AlarmBanner: return "alarmBanner";
        case HmiElementType::Image:       return "image";
        case HmiElementType::Trend:       return "trend";
        case HmiElementType::Input:       return "input";
        case HmiElementType::Slider:      return "slider";
        case HmiElementType::Switch:      return "switch";
        case HmiElementType::Combo:       return "combo";
        case HmiElementType::GroupBox:    return "groupBox";
        case HmiElementType::Gauge:       return "gauge";
        case HmiElementType::Rectangle:   return "rectangle";
        case HmiElementType::Ellipse:     return "ellipse";
        case HmiElementType::Line:        return "line";
    }
    return "label";
}

bool HmiElementTypeFromName(const std::string& s, HmiElementType& out)
{
    const std::string low = LowerAscii(TrimAscii(s));
    if (low == "label")   { out = HmiElementType::Label;   return true; }
    if (low == "lamp")    { out = HmiElementType::Lamp;    return true; }
    if (low == "button")  { out = HmiElementType::Button;  return true; }
    if (low == "numeric") { out = HmiElementType::Numeric; return true; }
    if (low == "bar")     { out = HmiElementType::Bar;     return true; }
    if (low == "alarmtable")  { out = HmiElementType::AlarmTable;  return true; }
    if (low == "alarmbanner") { out = HmiElementType::AlarmBanner; return true; }
    if (low == "image")   { out = HmiElementType::Image;   return true; }
    if (low == "trend")   { out = HmiElementType::Trend;   return true; }
    if (low == "input")   { out = HmiElementType::Input;   return true; }
    if (low == "slider")  { out = HmiElementType::Slider;  return true; }
    if (low == "switch")  { out = HmiElementType::Switch;  return true; }
    if (low == "combo")   { out = HmiElementType::Combo;   return true; }
    if (low == "groupbox"){ out = HmiElementType::GroupBox;return true; }
    if (low == "gauge")     { out = HmiElementType::Gauge;     return true; }
    if (low == "rectangle") { out = HmiElementType::Rectangle; return true; }
    if (low == "ellipse")   { out = HmiElementType::Ellipse;   return true; }
    if (low == "line")      { out = HmiElementType::Line;      return true; }
    return false;
}

const char* HmiImageModeName(HmiImageMode m)
{
    switch (m) {
        case HmiImageMode::Stretch: return "stretch";
        case HmiImageMode::Center:  return "center";
        case HmiImageMode::Tile:    return "tile";
        case HmiImageMode::Fit:     return "fit";
    }
    return "stretch";
}

bool HmiImageModeFromName(const std::string& s, HmiImageMode& out)
{
    const std::string low = LowerAscii(TrimAscii(s));
    if (low == "stretch") { out = HmiImageMode::Stretch; return true; }
    if (low == "center")  { out = HmiImageMode::Center;  return true; }
    if (low == "tile")    { out = HmiImageMode::Tile;    return true; }
    if (low == "fit")     { out = HmiImageMode::Fit;     return true; }
    return false;
}

bool ValidateHmiImageName(const std::string& name, std::string& err)
{
    err.clear();
    const std::string n = TrimAscii(name);
    if (n.empty()) {
        err = "图片名不能为空";
        return false;
    }
    if (n.size() > 64) {
        err = "图片名「" + n + "」太长（最多 64 个字符）";
        return false;
    }
    if (n == "." || n == "..") {
        err = "图片名不能是「" + n + "」";
        return false;
    }
    for (const char ch : n) {
        const unsigned char c = static_cast<unsigned char>(ch);
        const bool ok = std::isalnum(c) != 0 || ch == '_' || ch == '-' || ch == '.';
        if (!ok) {
            err = "图片名「" + n + "」只能用字母/数字/下划线/短横/点";
            return false;
        }
    }
    return true;
}

const HmiImage* FindHmiImage(const std::vector<HmiImage>& images, const std::string& name)
{
    const std::string want = LowerAscii(TrimAscii(name));
    if (want.empty()) return nullptr;
    for (const HmiImage& img : images)
        if (LowerAscii(TrimAscii(img.name)) == want) return &img;
    return nullptr;
}

bool IsHmiImageBase64(const std::string& text)
{
    if (text.empty()) return true;
    if (text.size() % 4 != 0) return false;
    std::size_t pad = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char ch = text[i];
        if (ch == '=') {
            // `=` 只允许出现在最后两位，且一旦出现就必须一直到结尾。
            ++pad;
            if (pad > 2 || i < text.size() - 2) return false;
            continue;
        }
        const unsigned char c = static_cast<unsigned char>(ch);
        const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                        (c >= '0' && c <= '9') || ch == '+' || ch == '/';
        if (!ok || pad != 0) return false;
    }
    return true;
}

const char* HmiAlarmBannerCriterionName(HmiAlarmBannerCriterion c)
{
    return c == HmiAlarmBannerCriterion::MostImportant ? "mostImportant" : "newest";
}

bool HmiAlarmBannerCriterionFromName(const std::string& s, HmiAlarmBannerCriterion& out)
{
    const std::string low = LowerAscii(TrimAscii(s));
    if (low == "newest") { out = HmiAlarmBannerCriterion::Newest; return true; }
    if (low == "mostimportant") {
        out = HmiAlarmBannerCriterion::MostImportant;
        return true;
    }
    return false;
}

bool SyncAlarmTextOnRenameOrMove(AlarmConfig& cfg,
                                 const std::string& oldName,
                                 const std::string& newName,
                                 const std::string& oldGroup,
                                 const std::string& newGroup)
{
    const std::string on = TrimAscii(oldName);
    const std::string nn = TrimAscii(newName);
    if (on.empty() || nn.empty()) return false;
    const std::string og = TrimAscii(oldGroup);
    const std::string ng = TrimAscii(newGroup);
    const bool nameChanged = LowerAscii(on) != LowerAscii(nn);
    const bool groupChanged = LowerAscii(og) != LowerAscii(ng);
    if (!nameChanged && !groupChanged) return false;

    auto findGrp = [&](const std::string& gname) -> AlarmGroupDef* {
        for (auto& g : cfg.groups)
            if (LowerAscii(TrimAscii(g.name)) == LowerAscii(gname)) return &g;
        return nullptr;
    };
    auto matchAlarmRow = [&](const std::string& id, std::string& suffixOut) -> bool {
        const std::string t = TrimAscii(id);
        if (LowerAscii(t) == LowerAscii(on)) { suffixOut.clear(); return true; }
        const std::string pfx = "##" + on + "##_";
        if (t.size() > pfx.size() && LowerAscii(t.substr(0, pfx.size())) == LowerAscii(pfx)) {
            suffixOut = t.substr(pfx.size());
            return true;
        }
        return false;
    };
    auto rekeyId = [&](const std::string& suffix) -> std::string {
        return suffix.empty() ? nn : ("##" + nn + "##_" + suffix);
    };

    AlarmGroupDef* srcGrp = og.empty() ? nullptr : findGrp(og);
    AlarmGroupDef* dstGrp = ng.empty() ? nullptr : findGrp(ng);
    if (srcGrp == nullptr) return false;
    bool changed = false;
    if (!srcGrp->textListName.empty()) {
        // 共享文本列表只做原地改名，不跨组搬迁
        if (nameChanged) {
            for (auto& tl : cfg.textLists) {
                if (LowerAscii(TrimAscii(tl.name)) != LowerAscii(TrimAscii(srcGrp->textListName)))
                    continue;
                for (auto& row : tl.list.rows) {
                    std::string sfx;
                    if (matchAlarmRow(row.id, sfx)) {
                        row.id = rekeyId(sfx);
                        changed = true;
                    }
                }
            }
        }
        return changed;
    }
    if (!groupChanged || dstGrp == nullptr || dstGrp == srcGrp || !dstGrp->textListName.empty()) {
        if (nameChanged) {
            for (auto& row : srcGrp->textList.rows) {
                std::string sfx;
                if (matchAlarmRow(row.id, sfx)) {
                    row.id = rekeyId(sfx);
                    changed = true;
                }
            }
        }
        return changed;
    }
    // 跨组移动：把旧组内嵌文本列表的对应行迁入目标组内嵌文本列表
    std::vector<AlarmTextListRow> moved;
    auto& srows = srcGrp->textList.rows;
    srows.erase(std::remove_if(srows.begin(), srows.end(),
                               [&](AlarmTextListRow& r) {
                                   std::string sfx;
                                   if (!matchAlarmRow(r.id, sfx)) return false;
                                   r.id = rekeyId(sfx);
                                   moved.push_back(std::move(r));
                                   return true;
                               }),
                srows.end());
    if (!moved.empty()) {
        if (dstGrp->textList.defaultLanguage.empty())
            dstGrp->textList.defaultLanguage = srcGrp->textList.defaultLanguage;
        for (auto& r : moved) {
            r.texts.resize(dstGrp->textList.languages.size());
            dstGrp->textList.rows.push_back(std::move(r));
        }
        changed = true;
    }
    return changed;
}

const char* HmiAlarmColumnTypeName(HmiAlarmColumnType t)
{
    switch (t) {
        case HmiAlarmColumnType::State:             return "state";
        case HmiAlarmColumnType::Name:              return "name";
        case HmiAlarmColumnType::Message:           return "message";
        case HmiAlarmColumnType::Priority:          return "priority";
        case HmiAlarmColumnType::Class:             return "class";
        case HmiAlarmColumnType::Group:             return "group";
        case HmiAlarmColumnType::Value:             return "value";
        case HmiAlarmColumnType::Timestamp:         return "timestamp";
        case HmiAlarmColumnType::Event:             return "event";
        case HmiAlarmColumnType::TimestampActive:   return "timestampActive";
        case HmiAlarmColumnType::TimestampInactive: return "timestampInactive";
        case HmiAlarmColumnType::TimestampAck:      return "timestampAck";
        case HmiAlarmColumnType::AckComment:        return "ackComment";
        case HmiAlarmColumnType::AckUser:           return "ackUser";
        case HmiAlarmColumnType::LatchVar1:         return "latch1";
        case HmiAlarmColumnType::LatchVar2:         return "latch2";
        case HmiAlarmColumnType::MessageN:          return "messageN";
    }
    return "state";
}

bool HmiAlarmColumnTypeFromName(const std::string& s, HmiAlarmColumnType& out)
{
    const std::string low = LowerAscii(TrimAscii(s));
    if (low == "state")             { out = HmiAlarmColumnType::State;             return true; }
    if (low == "name")              { out = HmiAlarmColumnType::Name;              return true; }
    if (low == "message")           { out = HmiAlarmColumnType::Message;           return true; }
    if (low == "priority")          { out = HmiAlarmColumnType::Priority;          return true; }
    if (low == "class")             { out = HmiAlarmColumnType::Class;             return true; }
    if (low == "group")             { out = HmiAlarmColumnType::Group;             return true; }
    if (low == "value")             { out = HmiAlarmColumnType::Value;             return true; }
    if (low == "timestamp")         { out = HmiAlarmColumnType::Timestamp;         return true; }
    if (low == "event")             { out = HmiAlarmColumnType::Event;             return true; }
    if (low == "timestampactive")   { out = HmiAlarmColumnType::TimestampActive;   return true; }
    if (low == "timestampinactive") { out = HmiAlarmColumnType::TimestampInactive; return true; }
    if (low == "timestampack")      { out = HmiAlarmColumnType::TimestampAck;      return true; }
    if (low == "ackcomment")        { out = HmiAlarmColumnType::AckComment;        return true; }
    if (low == "ackuser")           { out = HmiAlarmColumnType::AckUser;           return true; }
    if (low == "latch1")            { out = HmiAlarmColumnType::LatchVar1;         return true; }
    if (low == "latch2")            { out = HmiAlarmColumnType::LatchVar2;         return true; }
    if (low == "messagen" || low == "message_n") { out = HmiAlarmColumnType::MessageN; return true; }
    return false;
}

bool AlarmGroupFilterMatches(const std::string& rowGroup, const std::string& filter)
{
    const std::string group = TrimAscii(rowGroup);
    const std::string text = TrimAscii(filter);
    std::size_t pos = 0;
    while (pos <= text.size()) {
        const std::size_t comma = text.find(',', pos);
        const std::string token =
            TrimAscii(text.substr(pos, comma == std::string::npos ? std::string::npos
                                                                  : comma - pos));
        const std::string low = LowerAscii(token);
        if (low == "__all") return true;
        if (low == "__none") {
            if (group.empty()) return true;
        } else if (!group.empty() && low == LowerAscii(group)) {
            return true;
        }
        if (comma == std::string::npos) break;
        pos = comma + 1;
    }
    return false;
}

// 过滤串是"逗号分隔的组名列表或 __All"，不是自由文本：空串对侧会报
// NoAlarmGroupsSelected，空项（"A,,B"）与非法名字则永远匹配不到任何行 ——
// 后者在报警页上表现成"这条报警消失了"，比装载失败更难查，所以一起拒绝。
bool ValidateAlarmGroupFilter(const std::string& filter, std::string& err)
{
    err.clear();
    const std::string text = TrimAscii(filter);
    if (text.empty()) {
        err = "报警组过滤不能为空（__All = 全部，__none = 未分组）";
        return false;
    }
    std::size_t pos = 0;
    while (pos <= text.size()) {
        const std::size_t comma = text.find(',', pos);
        const std::string token =
            TrimAscii(text.substr(pos, comma == std::string::npos ? std::string::npos
                                                                  : comma - pos));
        if (token.empty()) {
            err = "报警组过滤里有空项（逗号之间不能为空）";
            return false;
        }
        const std::string low = LowerAscii(token);
        if (low != "__all" && low != "__none" && !IsAlarmObjectName(token)) {
            err = "报警组过滤里的「" + token + "」不是组名（只能用字母、数字和下划线，"
                  "或 __All / __none）";
            return false;
        }
        if (comma == std::string::npos) break;
        pos = comma + 1;
    }
    return true;
}

bool AlarmClassFilterMatches(const std::string& rowClass,
                             const std::vector<std::string>& classes)
{
    if (classes.empty()) return true;
    const std::string row = LowerAscii(TrimAscii(rowClass));
    for (const std::string& c : classes)
        if (row == LowerAscii(TrimAscii(c))) return true;
    return false;
}

bool ValidateAlarmClassFilter(const std::vector<std::string>& classes, std::string& err)
{
    err.clear();
    for (std::size_t i = 0; i < classes.size(); ++i) {
        const std::string name = TrimAscii(classes[i]);
        if (name.empty()) {
            err = "报警类过滤里有空项";
            return false;
        }
        if (!IsAlarmObjectName(name)) {
            err = "报警类过滤里的「" + name +
                  "」不是类名（只能用字母、数字和下划线）";
            return false;
        }
        for (std::size_t k = 0; k < i; ++k) {
            if (LowerAscii(TrimAscii(classes[k])) == LowerAscii(name)) {
                err = "报警类过滤里的「" + name + "」重了";
                return false;
            }
        }
    }
    return true;
}

namespace {
bool IsHmiHexColor(const std::string& s)
{
    if (s.size() != 7 || s[0] != '#') return false;
    for (std::size_t i = 1; i < s.size(); ++i) {
        if (!std::isxdigit(static_cast<unsigned char>(s[i]))) return false;
    }
    return true;
}
}  // namespace

bool HmiBackgroundIsDark(const std::string& background, const std::string& background2)
{
    const auto nibble = [](char ch) {
        const unsigned char c = static_cast<unsigned char>(ch);
        return std::isdigit(c) ? c - '0'
                               : static_cast<unsigned char>(std::tolower(c) - 'a' + 10);
    };
    // Rec. 601 亮度（整数，避免 128 灰被浮点误差判成"深"）；阈值 128 只用来分黑/白。
    const auto luma = [&nibble](const std::string& c) {
        const int r = nibble(c[1]) * 16 + nibble(c[2]);
        const int g = nibble(c[3]) * 16 + nibble(c[4]);
        const int b = nibble(c[5]) * 16 + nibble(c[6]);
        return 299 * r + 587 * g + 114 * b;
    };
    // 单色：原逻辑。渐变：按两色的平均亮度 —— 文字只有一种颜色，平均亮度是"两边
    // 都不至于完全看不清"的选择（深→浅的渐变上任何单色都会有一半对比度偏低）。
    const bool has1 = IsHmiHexColor(background);
    const bool has2 = IsHmiHexColor(background2);
    if (!has1 && !has2) return false;
    int sum = 0;
    int count = 0;
    if (has1) { sum += luma(background); ++count; }
    if (has2) { sum += luma(background2); ++count; }
    return sum / count < 128000;
}

std::vector<int> HmiDrawOrder(const std::vector<HmiElement>& elements)
{
    std::vector<int> order(elements.size());
    std::iota(order.begin(), order.end(), 0);
    // 稳定：同 z 保持声明序（老工程没有 z，绘制序就是声明序）。
    std::stable_sort(order.begin(), order.end(), [&elements](int a, int b) {
        return elements[std::size_t(a)].z < elements[std::size_t(b)].z;
    });
    return order;
}

namespace {
// 把 z 归一成"按当前绘制序的 0..n-1"。层级操作前调用：老工程全是 z=0（同值时
// 交换 z 没有任何效果），归一之后才谈得上"上移一层"。归一不改变绘制次序。
void NormalizeHmiZ(std::vector<HmiElement>& elements)
{
    const std::vector<int> order = HmiDrawOrder(elements);
    for (std::size_t i = 0; i < order.size(); ++i)
        elements[std::size_t(order[i])].z = static_cast<int>(i);
}
}  // namespace

void HmiRaiseElement(std::vector<HmiElement>& elements, int index)
{
    if (index < 0 || index >= static_cast<int>(elements.size())) return;
    NormalizeHmiZ(elements);
    const std::vector<int> order = HmiDrawOrder(elements);
    int at = -1;
    for (int i = 0; i < static_cast<int>(order.size()); ++i)
        if (order[std::size_t(i)] == index) { at = i; break; }
    if (at < 0 || at + 1 >= static_cast<int>(order.size())) return;
    std::swap(elements[std::size_t(index)].z,
              elements[std::size_t(order[std::size_t(at + 1)])].z);
}

void HmiLowerElement(std::vector<HmiElement>& elements, int index)
{
    if (index < 0 || index >= static_cast<int>(elements.size())) return;
    NormalizeHmiZ(elements);
    const std::vector<int> order = HmiDrawOrder(elements);
    int at = -1;
    for (int i = 0; i < static_cast<int>(order.size()); ++i)
        if (order[std::size_t(i)] == index) { at = i; break; }
    if (at <= 0) return;
    std::swap(elements[std::size_t(index)].z,
              elements[std::size_t(order[std::size_t(at - 1)])].z);
}

void HmiBringElementToFront(std::vector<HmiElement>& elements, int index)
{
    if (index < 0 || index >= static_cast<int>(elements.size())) return;
    NormalizeHmiZ(elements);
    const int old = elements[std::size_t(index)].z;
    for (auto& e : elements)
        if (e.z > old) --e.z;     // 比它高的整体下一格，次序不变
    elements[std::size_t(index)].z = static_cast<int>(elements.size()) - 1;
}

void HmiSendElementToBack(std::vector<HmiElement>& elements, int index)
{
    if (index < 0 || index >= static_cast<int>(elements.size())) return;
    NormalizeHmiZ(elements);
    const int old = elements[std::size_t(index)].z;
    for (auto& e : elements)
        if (e.z < old) ++e.z;
    elements[std::size_t(index)].z = 0;
}

void HmiAlignElement(HmiElement& element, HmiPageAlign how, int pageW, int pageH)
{
    switch (how) {
        case HmiPageAlign::Left:    element.x = 0; break;
        case HmiPageAlign::CenterH: element.x = (pageW - element.w) / 2; break;
        case HmiPageAlign::Right:   element.x = pageW - element.w; break;
        case HmiPageAlign::Top:     element.y = 0; break;
        case HmiPageAlign::CenterV: element.y = (pageH - element.h) / 2; break;
        case HmiPageAlign::Bottom:  element.y = pageH - element.h; break;
    }
    element.x = std::clamp(element.x, 0, std::max(0, pageW - element.w));
    element.y = std::clamp(element.y, 0, std::max(0, pageH - element.h));
}

int FindHmiPage(const std::vector<HmiPage>& pages, const std::string& name)
{
    const std::string want = LowerAscii(TrimAscii(name));
    if (want.empty()) return -1;
    for (size_t i = 0; i < pages.size(); ++i) {
        if (LowerAscii(TrimAscii(pages[i].name)) == want) return static_cast<int>(i);
    }
    return -1;
}

void RenameHmiPage(VisualizationConfig& cfg, int index, const std::string& newName)
{
    if (index < 0 || index >= static_cast<int>(cfg.pages.size())) return;
    HmiPage& page = cfg.pages[static_cast<size_t>(index)];
    const std::string oldName = page.name;
    if (LowerAscii(TrimAscii(oldName)) == LowerAscii(TrimAscii(newName))) {
        // 只差大小写也算改名（写回原名的大小写），目标要跟着改。
        page.name = newName;
        for (auto& p : cfg.pages) {
            for (auto& e : p.elements) {
                if (e.type == HmiElementType::Button &&
                    LowerAscii(TrimAscii(e.page)) == LowerAscii(TrimAscii(oldName))) {
                    e.page = newName;
                }
            }
        }
        return;
    }
    page.name = newName;
    for (auto& p : cfg.pages) {
        for (auto& e : p.elements) {
            if (e.type != HmiElementType::Button) continue;
            if (LowerAscii(TrimAscii(e.page)) == LowerAscii(TrimAscii(oldName)))
                e.page = newName;
        }
    }
}

int HmiPageIncomingRefs(const VisualizationConfig& cfg, int index,
                        std::vector<std::string>* where)
{
    if (index < 0 || index >= static_cast<int>(cfg.pages.size())) return 0;
    const std::string& target = cfg.pages[static_cast<size_t>(index)].name;
    int count = 0;
    for (const auto& p : cfg.pages) {
        for (const auto& e : p.elements) {
            if (e.type != HmiElementType::Button) continue;
            if (LowerAscii(TrimAscii(e.page)) != LowerAscii(TrimAscii(target))) continue;
            ++count;
            if (where != nullptr) {
                std::string label = TrimAscii(e.text);
                if (label.empty()) label = TrimAscii(e.var);
                if (label.empty()) label = "无标题";
                where->push_back("画面「" + TrimAscii(p.name) + "」的按钮「" + label + "」");
            }
        }
    }
    return count;
}

bool ValidateVisualization(const VisualizationConfig& cfg, std::string& err)
{
    err.clear();
    // 图片表：名字合法且大小写不敏感唯一、数据是 base64、单张与合计都不越界。
    // 这里不做"超限就截断"—— 静默丢图会让工程看起来正常、画出来是空框。
    if (static_cast<int>(cfg.images.size()) > kMaxHmiImages) {
        err = "图片太多（最多 " + std::to_string(kMaxHmiImages) + " 张）";
        return false;
    }
    std::size_t total = 0;
    for (size_t i = 0; i < cfg.images.size(); ++i) {
        const HmiImage& img = cfg.images[i];
        std::string why;
        if (!ValidateHmiImageName(img.name, why)) {
            err = "第 " + std::to_string(i + 1) + " 张图片：" + why;
            return false;
        }
        for (size_t k = 0; k < i; ++k) {
            if (LowerAscii(TrimAscii(cfg.images[k].name)) ==
                LowerAscii(TrimAscii(img.name))) {
                err = "图片名「" + img.name + "」重了";
                return false;
            }
        }
        if (!IsHmiImageBase64(img.data)) {
            err = "图片「" + img.name + "」的数据不是合法的 base64";
            return false;
        }
        if (img.data.size() > kMaxHmiImageData) {
            err = "图片「" + img.name + "」太大（单张上限 " +
                  std::to_string(kMaxHmiImageData / 1024) + " KB 的 base64）";
            return false;
        }
        total += img.data.size();
    }
    if (total > kMaxHmiImageTotal) {
        err = "图片合计太大（上限 " + std::to_string(kMaxHmiImageTotal / (1024 * 1024)) +
              " MB 的 base64）";
        return false;
    }
    for (size_t p = 0; p < cfg.pages.size(); ++p) {
        const HmiPage& page = cfg.pages[p];
        const std::string where = "第 " + std::to_string(p + 1) + " 个画面";
        const std::string name = TrimAscii(page.name);
        if (name.empty()) {
            err = where + "没有名字";
            return false;
        }
        for (size_t k = 0; k < p; ++k) {
            if (LowerAscii(TrimAscii(cfg.pages[k].name)) == LowerAscii(name)) {
                err = "画面名「" + name + "」重了";
                return false;
            }
        }
        if (page.width < 200 || page.width > 4000 || page.height < 200 ||
            page.height > 4000) {
            err = "画面「" + name + "」的尺寸必须在 200..4000 像素";
            return false;
        }
        if (!page.background.empty() && !IsHmiHexColor(page.background)) {
            err = "画面「" + name + "」的背景色必须是 #RRGGBB（空 = 默认背景）";
            return false;
        }
        if (!page.background2.empty() && !IsHmiHexColor(page.background2)) {
            err = "画面「" + name + "」的渐变第二色必须是 #RRGGBB（空 = 不做渐变）";
            return false;
        }
        if (page.gradient < 0 || page.gradient > 3) {
            err = "画面「" + name + "」的渐变方向无效（0 无 / 1 水平 / 2 垂直 / 3 对角）";
            return false;
        }
        if (page.gradient != 0 && page.background2.empty()) {
            err = "画面「" + name + "」设了渐变方向却没有第二色";
            return false;
        }
        if (page.gridSize < 2 || page.gridSize > 100) {
            err = "画面「" + name + "」的网格间距必须在 2..100 像素";
            return false;
        }
        if (!page.backgroundImage.empty()) {
            if (FindHmiImage(cfg.images, page.backgroundImage) == nullptr) {
                err = "画面「" + name + "」的背景图「" + page.backgroundImage +
                      "」不在图片表里";
                return false;
            }
            if (!IsValidHmiImageMode(page.backgroundImageMode)) {
                err = "画面「" + name + "」的背景图显示方式无效（0 拉伸 / 1 居中 / " +
                      "2 平铺 / 3 等比适应）";
                return false;
            }
        }
        for (size_t i = 0; i < page.elements.size(); ++i) {
            const HmiElement& e = page.elements[i];
            const std::string at = "画面「" + name + "」的第 " +
                                   std::to_string(i + 1) + " 个元素";
            if (e.w < 8 || e.h < 8) {
                err = at + "太小（至少 8×8）";
                return false;
            }
            if (e.x < 0 || e.y < 0 || e.x + e.w > page.width ||
                e.y + e.h > page.height) {
                err = at + "超出画面边界";
                return false;
            }
            if (e.z < -1000 || e.z > 1000) {
                err = at + "的层级超出 -1000..1000";
                return false;
            }
            if (e.rotation != 0 && e.rotation != 90 && e.rotation != 180 &&
                e.rotation != 270) {
                err = at + "的旋转只能是 0/90/180/270 度";
                return false;
            }
            if (IsAlarmHmiElement(e.type)) {
                std::string why;
                if (!ValidateAlarmGroupFilter(e.alarmFilter, why)) {
                    err = at + "的报警组过滤：" + why;
                    return false;
                }
                if (!ValidateAlarmClassFilter(e.alarmClasses, why)) {
                    err = at + "的" + why;
                    return false;
                }
                if (e.alarmPriorityFrom < 0 || e.alarmPriorityFrom > 255 ||
                    e.alarmPriorityTo < 0 || e.alarmPriorityTo > 255 ||
                    e.alarmPriorityFrom > e.alarmPriorityTo) {
                    err = at + "的优先级范围无效（0..255 且 低值 <= 高值）";
                    return false;
                }
                for (std::size_t c = 0; c < e.alarmColumns.size(); ++c) {
                    const HmiAlarmColumn& col = e.alarmColumns[c];
                    if (col.width < 0 || col.width > 2000) {
                        err = at + "的第 " + std::to_string(c + 1) +
                              " 列宽度超出 0..2000";
                        return false;
                    }
                    if (col.align < 0 || col.align > 2) {
                        err = at + "的第 " + std::to_string(c + 1) +
                              " 列对齐无效（0 左 / 1 中 / 2 右）";
                        return false;
                    }
                    if (col.color < -1 || col.color > 3) {
                        err = at + "的第 " + std::to_string(c + 1) +
                              " 列颜色超出 -1..3（-1 = 跟表格文字色）";
                        return false;
                    }
                    if (col.type == HmiAlarmColumnType::MessageN &&
                        (col.messageIndex < 1 || col.messageIndex > 32)) {
                        err = at + "的第 " + std::to_string(c + 1) +
                              " 列消息序号超出 1..32";
                        return false;
                    }
                    for (std::size_t k = 0; k < c; ++k) {
                        if (e.alarmColumns[k].type == col.type &&
                            (col.type != HmiAlarmColumnType::MessageN ||
                             e.alarmColumns[k].messageIndex == col.messageIndex)) {
                            err = at + "的列「" +
                                  HmiAlarmColumnTypeName(col.type) + "」重复了";
                            return false;
                        }
                    }
                }
                // 元素级显示属性（对侧"显示"面）：行高与滚动条是像素值，越界会让
                // 表格整个塌掉；日期/时间格式是自由文本，只防"无限长"。
                if (e.rowHeight < 12 || e.rowHeight > 80) {
                    err = at + "的行高超出 12..80";
                    return false;
                }
                if (e.rowHeaderWidth < 0 || e.rowHeaderWidth > 240) {
                    err = at + "的行表头宽超出 0..240";
                    return false;
                }
                if (e.scrollBarSize != 0 && (e.scrollBarSize < 8 || e.scrollBarSize > 40)) {
                    err = at + "的滚动条大小超出 8..40（0 = 不显示）";
                    return false;
                }
                if (e.dateFormat.size() > 32 || e.timeFormat.size() > 32) {
                    err = at + "的日期/时间格式太长（各限 32 个字符）";
                    return false;
                }
            } else if (e.type != HmiElementType::Label &&
                       e.type != HmiElementType::Image &&
                       e.type != HmiElementType::GroupBox &&
                       !IsShapeHmiElement(e.type) && TrimAscii(e.var).empty() &&
                       // 纯导航按钮（跳转画面、不写变量）是正常用法，不逼着绑假变量。
                       !(e.type == HmiElementType::Button && !TrimAscii(e.page).empty())) {
                err = at + "没有绑定变量";
                return false;
            }
            // 跳转目标：必须在画面表里（名字唯一性是大小写不敏感判的，这里同口径），
            // 且不能指向自己所在的画面 —— 那种按钮点下去什么都不发生，等于坏按钮。
            if (e.type == HmiElementType::Button && !TrimAscii(e.page).empty()) {
                const int found = FindHmiPage(cfg.pages, e.page);
                if (found < 0) {
                    err = at + "跳转的画面「" + e.page + "」不存在";
                    return false;
                }
                if (found == static_cast<int>(p)) {
                    err = at + "跳转的画面就是它自己所在的画面";
                    return false;
                }
            }
            if (e.type == HmiElementType::Image && !e.image.empty()) {
                if (FindHmiImage(cfg.images, e.image) == nullptr) {
                    err = at + "的图片「" + e.image + "」不在图片表里";
                    return false;
                }
                if (!IsValidHmiImageMode(e.imageMode)) {
                    err = at + "的图片显示方式无效（0 拉伸 / 1 居中 / 2 平铺 / " +
                          "3 等比适应）";
                    return false;
                }
            }
            if (e.type == HmiElementType::Button) {
                if (!e.image.empty() && FindHmiImage(cfg.images, e.image) == nullptr) {
                    err = at + "的按钮常态图片「" + e.image + "」不在图片表里";
                    return false;
                }
                if (!e.imagePressed.empty() && FindHmiImage(cfg.images, e.imagePressed) == nullptr) {
                    err = at + "的按钮按下图片「" + e.imagePressed + "」不在图片表里";
                    return false;
                }
            }
            if (e.type == HmiElementType::Trend) {
                if (e.trendWindow < 5 || e.trendWindow > 3600) {
                    err = at + "的趋势时间窗口超出 5..3600 秒";
                    return false;
                }
            }
            if ((e.type == HmiElementType::Bar || e.type == HmiElementType::Trend ||
                 e.type == HmiElementType::Slider || e.type == HmiElementType::Input ||
                 e.type == HmiElementType::Gauge) &&
                (!std::isfinite(e.min) || !std::isfinite(e.max) || !(e.min < e.max))) {
                const char* kindName =
                    e.type == HmiElementType::Bar ? "的棒图量程无效（要求 min < max）"
                    : e.type == HmiElementType::Trend ? "的趋势量程无效（要求 min < max）"
                    : e.type == HmiElementType::Slider ? "的滑块量程无效（要求 min < max）"
                    : e.type == HmiElementType::Gauge ? "的仪表盘量程无效（要求 min < max）"
                                                      : "的数值输入量程无效（要求 min < max）";
                err = at + kindName;
                return false;
            }
        }
    }
    return true;
}

nlohmann::json ProjectDoc::ToJson() const {
    nlohmann::json j = ProgramToJson(*this);
    j["ethercat"] = EtherCatToJson(ethercat);
    j["io"] = IoToJson(io);
    j["network"] = NetworkToJson(network);   // 网络组态（端口矩阵 + 服务端口）
    j["memory"] = MemoryToJson(memory);       // 记忆区划分（各区容量上限）
    if (!localHsio.IsDefault())
        j["localHsio"] = LocalHsioToJson(localHsio);
    // Device table: always written (an empty table still writes the one default device).
    // Writing an empty array would make "never written" and "written empty" look the same,
    // while both mean one device on the tree -- better to say it on the write side than to
    // let the read side guess.
    {
        nlohmann::json devArr = nlohmann::json::array();
        const std::vector<DeviceInstance> devs = EffectiveDevices(devices);
        const int active = EffectiveActiveDeviceIndex(*this);
        for (size_t i = 0; i < devs.size(); ++i) {
            const DeviceInstance& d = devs[i];
            nlohmann::json dj = {{"name", d.name}, {"type", d.typeId}};
            if (d.params.is_object() && !d.params.empty()) dj["params"] = d.params;
            // Only an inactive device carries its own context here. The active one's
            // program and I/O configuration are the root fields of this file, so there
            // is exactly one writable copy of each.
            if (static_cast<int>(i) != active) {
                if (!d.applications.empty()) {
                    nlohmann::json apps = nlohmann::json::array();
                    for (const auto& a : d.applications) {
                        nlohmann::json aj = {{"name", a.name}};
                        if (a.program.is_object()) aj["program"] = a.program;
                        apps.push_back(std::move(aj));
                    }
                    dj["applications"] = std::move(apps);
                    if (!d.activeApplication.empty())
                        dj["activeApplication"] = d.activeApplication;
                }
                if (d.ioConfig.is_object() && !d.ioConfig.empty())
                    dj["ioConfig"] = d.ioConfig;
            }
            devArr.push_back(std::move(dj));
        }
        j["devices"] = std::move(devArr);
    }
    // Active device (the download target): only when it is not the first one, so a
    // single-device project keeps its old shape.
    {
        const std::vector<DeviceInstance> devs = EffectiveDevices(devices);
        const int active = EffectiveActiveDeviceIndex(*this);
        if (active > 0 && active < static_cast<int>(devs.size()))
            j["activeDevice"] = devs[static_cast<size_t>(active)].name;
    }
    // Applications: written only when the project has more than the default one (or a
    // renamed one). The loaded application's program is the root fields above; every
    // other application carries its snapshot here, never both.
    {
        const std::vector<ApplicationInstance> apps = EffectiveApplications(applications);
        const int active = EffectiveActiveApplicationIndex(*this);
        const bool nonDefault = apps.size() > 1 || apps[0].name != "Application" ||
                                active != 0 || !apps[0].program.is_null();
        if (nonDefault) {
            nlohmann::json arr = nlohmann::json::array();
            for (size_t i = 0; i < apps.size(); ++i) {
                nlohmann::json aj = {{"name", apps[i].name}};
                if (static_cast<int>(i) != active && apps[i].program.is_object())
                    aj["program"] = apps[i].program;
                arr.push_back(std::move(aj));
            }
            j["applications"] = std::move(arr);
            j["activeApplication"] = apps[static_cast<size_t>(active)].name;
        }
    }
    return j;
}

std::string ProjectDoc::SaveToString(std::string* err) const {
    if (err) err->clear();
    try {
        return ToJson().dump(2);
    } catch (const std::exception& e) {  // 例：ladder 含非法 UTF-8
        if (err) *err = std::string("ldproj dump: ") + e.what();
        return {};
    }
}

bool ProjectDoc::FromJson(const nlohmann::json& j, ProjectDoc& out, std::string& err) {
    out = ProjectDoc{};
    if (!j.is_object()) { err = "ldproj: not an object"; return false; }
    if (!j.contains("format") || !j.at("format").is_number()) {
        err = "ldproj.format: missing";
        return false;
    }
    out.format = j.at("format").get<int>();
    if (out.format != 2 && out.format != 3 && out.format != 4 && out.format != 5 &&
        out.format != 6) {
        err = "ldproj.format: must be 2, 3, 4, 5 or 6";
        return false;
    }
    if (j.contains("ladder")) {
        if (!j.at("ladder").is_object()) {
            err = "ldproj.ladder: must be object";
            return false;
        }
        out.ladder = j.at("ladder");
    }  // 缺省 = 新版纯 POU 工程（无顶层镜像）

    if (out.format == 2) {
        // v2：st 文本数组 -> ST POU
        if (j.contains("st") && j.at("st").is_array())
            ImportV2St(j.at("st"), out.pous);
    } else {
        if (j.contains("pous")) {
            const nlohmann::json& pousArr = j.at("pous");
            if (!pousArr.is_array()) { err = "ldproj.pous: must be array"; return false; }
            for (size_t i = 0; i < pousArr.size(); ++i) {
                PouDoc p;
                if (!LoadPou(pousArr[i], p, "ldproj.pous[" + std::to_string(i) + "]", err))
                    return false;
                out.pous.push_back(std::move(p));
            }
        }
        // POU 分组台账（可选；缺省 = 没有文件夹）。每一级前缀都补进台账：文件里
        // 可能只写了 "A/B" 的叶子，缺了 "A" 树就渲染不出中间层。
        if (j.contains("pouFolders") && !j.at("pouFolders").is_null()) {
            const nlohmann::json& folders = j.at("pouFolders");
            if (!folders.is_array()) { err = "ldproj.pouFolders: must be array"; return false; }
            for (size_t i = 0; i < folders.size(); ++i) {
                const std::string p = "ldproj.pouFolders[" + std::to_string(i) + "]";
                if (!folders[i].is_string()) { err = p + ": must be string"; return false; }
                const std::string folder = folders[i].get<std::string>();
                std::string why;
                if (!GroupPathValid(folder, &why)) {
                    err = p + ": 非法分组路径 \"" + folder + "\"：" + why;
                    return false;
                }
                EnsureFolderPath(out.pouFolders, folder);
            }
        }
        // POU 归属的文件夹必须真的出现在树里（手写工程可能只写了 group 没写台账）
        for (const auto& p : out.pous) EnsureFolderPath(out.pouFolders, p.group);
        if (j.contains("globals") &&
            !LoadVarDecls(j.at("globals"), out.globals, "ldproj.globals", err))
            return false;
        if (j.contains("tasks") &&
            !LoadTasks(j.at("tasks"), out.tasks, "ldproj.tasks", err))
            return false;
        // 数据类型声明（可选；缺省 = 工程未声明 TYPE）
        if (j.contains("stTypes") &&
            !ReadString(j, "stTypes", "", out.stTypes, "ldproj", err))
            return false;
        // 配置源（可选；缺省 = 工程不按 CONFIGURATION 跑，仍用 tasks 段）
        if (j.contains("config") &&
            !ReadString(j, "config", "", out.configText, "ldproj", err))
            return false;
        // 库台账（可选；缺省 = 工程没引用库）
        if (j.contains("libraries") && !j.at("libraries").is_null()) {
            const nlohmann::json& libs = j.at("libraries");
            if (!libs.is_array()) { err = "ldproj.libraries: must be array"; return false; }
            for (size_t i = 0; i < libs.size(); ++i) {
                const nlohmann::json& e = libs[i];
                const std::string p = "ldproj.libraries[" + std::to_string(i) + "]";
                if (!e.is_object()) { err = p + ": must be object"; return false; }
                LibraryRef l;
                if (!ReadString(e, "name", "", l.name, p, err)) return false;
                if (l.name.empty()) { err = p + ".name: empty"; return false; }
                ReadOptStr(e, "version", l.version);
                ReadOptStr(e, "vendor", l.vendor);
                ReadOptStr(e, "file", l.file);
                ReadOptStr(e, "constraint", l.constraint);
                if (e.contains("dependencies") && !e.at("dependencies").is_null()) {
                    const nlohmann::json& deps = e.at("dependencies");
                    if (!deps.is_array()) {
                        err = p + ".dependencies: must be array";
                        return false;
                    }
                    for (const auto& dj : deps) {
                        if (!dj.is_object()) { err = p + ".dependencies[]: must be object"; return false; }
                        LibraryDep d;
                        if (!ReadString(dj, "name", "", d.name,
                                        p + ".dependencies", err))
                            return false;
                        if (d.name.empty()) { err = p + ".dependencies[].name: empty"; return false; }
                        ReadOptStr(dj, "constraint", d.constraint);
                        l.dependencies.push_back(std::move(d));
                    }
                }
                auto readStrArr = [&](const char* key, std::vector<std::string>& dst) -> bool {
                    if (!e.contains(key)) return true;
                    const nlohmann::json& a = e.at(key);
                    if (!a.is_array()) { err = std::string(p) + "." + key + ": must be array"; return false; }
                    for (const auto& s : a) {
                        if (!s.is_string()) { err = std::string(p) + "." + key + ": must be strings"; return false; }
                        dst.push_back(s.get<std::string>());
                    }
                    return true;
                };
                if (!readStrArr("pous", l.pous)) return false;
                if (!readStrArr("types", l.types)) return false;
                if (!readStrArr("globals", l.globals)) return false;
                if (e.contains("params") && !e.at("params").is_null()) {
                    const nlohmann::json& parr = e.at("params");
                    if (!parr.is_array()) { err = p + ".params: must be array"; return false; }
                    for (const auto& pj : parr) {
                        if (!pj.is_object()) { err = p + ".params[]: must be object"; return false; }
                        LibraryParam lp;
                        if (!ReadString(pj, "name", "", lp.name, p + ".params", err)) return false;
                        if (lp.name.empty()) { err = p + ".params[].name: empty"; return false; }
                        ReadOptStr(pj, "type", lp.type);
                        if (lp.type.empty()) lp.type = "DINT";
                        if (pj.contains("defaultValue") && pj.at("defaultValue").is_number_integer())
                            lp.defaultValue = pj.at("defaultValue").get<long long>();
                        lp.value = lp.defaultValue;
                        if (pj.contains("value") && pj.at("value").is_number_integer())
                            lp.value = pj.at("value").get<long long>();
                        ReadOptStr(pj, "description", lp.description);
                        l.params.push_back(std::move(lp));
                    }
                }
                out.libraries.push_back(std::move(l));
            }
        }
    }

    if (j.contains("ir")) {
        if (!IrFromJson(j.at("ir"), out.ir, err)) return false;
    }  // 缺省 = 新版工程仅按 POU 存 ir

    MigrateLegacyLadder(out);  // 旧版顶层 ladder -> 首个 "Main" LD POU

    if (j.contains("ethercat") &&
        !LoadEtherCat(j.at("ethercat"), out.ethercat, err, &out.loadWarnings))
        return false;
    // I/O 绑定（可选；缺省 = virtual + 16/16 字节直线映射，老工程行为不变）
    if (j.contains("io") && !LoadIo(j.at("io"), out.io, err))
        return false;
    // 网络组态（可选；缺省 = 默认端口矩阵 + 服务端口常量值，老工程行为不变）
    if (j.contains("network") && !j.at("network").is_null() &&
        !LoadNetwork(j.at("network"), out.network, err))
        return false;
    // 记忆区划分（可选；缺省 = MemoryConfig 缺省容量，老工程照常装载）
    if (j.contains("memory") && !j.at("memory").is_null() &&
        !LoadMemory(j.at("memory"), out.memory, err))
        return false;
    // 微分监视器登记（可选；缺省 = 空，老工程照常装载）。非法行（无名/条件
    // 不在记号表）丢弃而不是整份拒绝 —— 监视登记是辅助配置，不值得为它拦工程
    if (j.contains("edgeMonitor") && j.at("edgeMonitor").is_array()) {
        static const char* const kConds[] = {"rise", "fall"};
        for (const auto& e : j.at("edgeMonitor")) {
            if (!e.is_object() || !e.contains("name") || !e.at("name").is_string())
                continue;
            const std::string name = e.at("name").get<std::string>();
            if (name.empty()) continue;
            EdgeMonitorEntry entry;
            entry.name = name;
            if (e.contains("condition") && e.at("condition").is_string()) {
                const std::string c = e.at("condition").get<std::string>();
                if (std::find(std::begin(kConds), std::end(kConds), c) ==
                    std::end(kConds))
                    continue;
                entry.condition = c;
            }
            if (e.contains("comment") && e.at("comment").is_string())
                entry.comment = e.at("comment").get<std::string>();
            out.edgeMonitor.push_back(std::move(entry));
        }
    }
    // 本地高速IO（可选；缺省 = 全通道关闭 + 默认滤波/输出保持，老工程照常装载）。
    // 布尔/整数数组长了按前 n 个收、短了按缺省补：组态段不值得为长度拦整份工程，
    // 滤波越界按边界夹住（0..1000），页签一打开就能看到夹过的值。
    if (j.contains("localHsio") && j.at("localHsio").is_object()) {
        const nlohmann::json& lh = j.at("localHsio");
        LocalHsioConfig& L = out.localHsio;
        auto boolArrayOf = [&lh](const char* key, bool* dst, int n) {
            if (!lh.contains(key) || !lh.at(key).is_array()) return;
            int k = 0;
            for (const auto& e : lh.at(key)) {
                if (k >= n) break;
                dst[k++] = e.is_boolean() && e.get<bool>();
            }
        };
        boolArrayOf("hsc", L.hsc, LocalHsioConfig::kHscCount);
        boolArrayOf("pwm", L.pwm, LocalHsioConfig::kPwmCount);
        boolArrayOf("yPreset", L.yPreset, LocalHsioConfig::kYCount);
        auto intArrayOf = [&lh](const char* key, int* dst, int n, int lo, int hi) {
            if (!lh.contains(key) || !lh.at(key).is_array()) return;
            int k = 0;
            for (const auto& e : lh.at(key)) {
                if (k >= n) break;
                dst[k++] = e.is_number_integer()
                               ? std::clamp(e.get<int>(), lo, hi) : dst[k];
            }
        };
        intArrayOf("pwmFreq", L.pwmFreq, LocalHsioConfig::kPwmCount,
                   LocalHsioConfig::kFreqMin, LocalHsioConfig::kFreqMax);
        intArrayOf("pwmDuty", L.pwmDuty, LocalHsioConfig::kPwmCount,
                   LocalHsioConfig::kDutyMin, LocalHsioConfig::kDutyMax);
        if (lh.contains("generalFilterMs") && lh.at("generalFilterMs").is_number_integer())
            L.generalFilterMs = lh.at("generalFilterMs").get<int>();
        if (lh.contains("highSpeedFilterNs200") &&
            lh.at("highSpeedFilterNs200").is_number_integer())
            L.highSpeedFilterNs200 = lh.at("highSpeedFilterNs200").get<int>();
        L.generalFilterMs = std::clamp(L.generalFilterMs, 0, 1000);
        L.highSpeedFilterNs200 = std::clamp(L.highSpeedFilterNs200, 0, 1000);
        if (lh.contains("holdOnStop") && lh.at("holdOnStop").is_boolean())
            L.holdOnStop = lh.at("holdOnStop").get<bool>();
    }

    // 符号配置（可选；缺省 = 全导出）。名字去空、去重（大小写不敏感：IEC 标识符
    // 本就不区分大小写，同一名字两种拼法进表会让"勾掉一个"变成只勾掉一半）。
    if (j.contains("symbols") && j.at("symbols").is_object()) {
        const nlohmann::json& sy = j.at("symbols");
        // One reader for all three lists: trim, drop empties, case-insensitive dedupe
        // (first spelling wins -- the same rule the export list has always had).
        auto readNames = [](const nlohmann::json& arr) {
            std::vector<std::string> out;
            if (!arr.is_array()) return out;
            for (const auto& e : arr) {
                if (!e.is_string()) continue;
                const std::string n = TrimAscii(e.get<std::string>());
                if (n.empty()) continue;
                bool dup = false;
                for (const auto& s : out)
                    if (LowerAscii(s) == LowerAscii(n)) dup = true;
                if (!dup) out.push_back(n);
            }
            return out;
        };
        if (sy.contains("exclude")) out.symbols.exclude = readNames(sy.at("exclude"));
        if (sy.contains("readOnly")) out.symbols.readOnly = readNames(sy.at("readOnly"));
        if (sy.contains("readWrite")) out.symbols.readWrite = readNames(sy.at("readWrite"));
        if (sy.contains("writeOnly")) out.symbols.writeOnly = readNames(sy.at("writeOnly"));
        // The same symbol in two permission lists is a self-contradictory file, not a
        // tie to break silently: reject the whole project and name the symbol.
        std::string symErr;
        if (!ValidateSymbolConfig(out.symbols, &symErr)) {
            err = symErr;
            return false;
        }
    }

    // Devices (optional; absent = an old project with one default controller). A bad
    // entry **rejects the whole file**: the device table says which controller this
    // project is for, and reading half of it would leave the user believing the project
    // is still bound to the dropped controller.
    if (j.contains("activeDevice") && !j.at("activeDevice").is_null()) {
        if (!j.at("activeDevice").is_string()) {
            err = "ldproj.activeDevice: must be string";
            return false;
        }
        out.activeDevice = TrimAscii(j.at("activeDevice").get<std::string>());
    }
    if (j.contains("devices") && !j.at("devices").is_null()) {
        const nlohmann::json& devArr = j.at("devices");
        if (!devArr.is_array()) { err = "ldproj.devices: must be array"; return false; }
        // An empty array means "no device declared", the same as a missing key (count it
        // as one default controller). This case cannot be skipped: hand-edited files and
        // any lazy writer will hit it, and rejecting emptiness makes such a project refuse
        // to open even though it only means "nothing said".
        if (!devArr.empty()) {
            for (size_t i = 0; i < devArr.size(); ++i) {
                const std::string where = "ldproj.devices[" + std::to_string(i) + "]";
                if (!devArr[i].is_object()) { err = where + ": must be object"; return false; }
                const nlohmann::json& dj = devArr[i];
                for (auto it = dj.begin(); it != dj.end(); ++it) {
                    const std::string k = it.key();
                    if (k != "name" && k != "type" && k != "params" && k != "applications" &&
                        k != "activeApplication" && k != "ioConfig") {
                        err = where + ": 不认识的键「" + k + "」";
                        return false;
                    }
                }
                DeviceInstance d;
                if (dj.contains("name") && dj.at("name").is_string())
                    d.name = TrimAscii(dj.at("name").get<std::string>());
                if (dj.contains("type") && dj.at("type").is_string())
                    d.typeId = dj.at("type").get<std::string>();
                if (dj.contains("params") && dj.at("params").is_object())
                    d.params = dj.at("params");
                // An inactive device's own context. Its applications are complete
                // snapshots: a null program here would mean the program lives in two
                // places at once, which is the state this model forbids.
                if (dj.contains("applications") && !dj.at("applications").is_null()) {
                    const nlohmann::json& dapps = dj.at("applications");
                    if (!dapps.is_array()) {
                        err = where + ".applications: must be array";
                        return false;
                    }
                    for (size_t k = 0; k < dapps.size(); ++k) {
                        const std::string w2 =
                            where + ".applications[" + std::to_string(k) + "]";
                        if (!dapps[k].is_object()) {
                            err = w2 + ": must be object";
                            return false;
                        }
                        ApplicationInstance app;
                        if (!ReadString(dapps[k], "name", "", app.name, w2, err))
                            return false;
                        app.name = TrimAscii(app.name);
                        if (app.name.empty()) {
                            err = w2 + ": 应用名不能为空";
                            return false;
                        }
                        if (dapps[k].contains("program") &&
                            !dapps[k].at("program").is_null()) {
                            if (!dapps[k].at("program").is_object()) {
                                err = w2 + ".program: must be object";
                                return false;
                            }
                            app.program = dapps[k].at("program");
                        }
                        if (!app.program.is_object()) {
                            err = w2 + ": 未激活设备上的应用「" + app.name +
                                  "」必须带程序快照";
                            return false;
                        }
                        d.applications.push_back(std::move(app));
                    }
                }
                if (dj.contains("activeApplication") &&
                    !dj.at("activeApplication").is_null()) {
                    if (!dj.at("activeApplication").is_string()) {
                        err = where + ".activeApplication: must be string";
                        return false;
                    }
                    d.activeApplication =
                        TrimAscii(dj.at("activeApplication").get<std::string>());
                }
                if (dj.contains("ioConfig") && !dj.at("ioConfig").is_null()) {
                    if (!dj.at("ioConfig").is_object()) {
                        err = where + ".ioConfig: must be object";
                        return false;
                    }
                    // Parse it now. A snapshot that only fails when the user switches
                    // devices would be saved back as-is, and the project would be
                    // broken at the next switch with no way to tell when it happened.
                    ProjectDoc probe;
                    std::string cerr;
                    if (!ApplyDeviceConfig(probe, dj.at("ioConfig"), cerr)) {
                        err = where + ".ioConfig: " + cerr;
                        return false;
                    }
                    d.ioConfig = dj.at("ioConfig");
                }
                out.devices.push_back(std::move(d));
            }
            // Clamp parameter values that the installed description no longer accepts
            // (a tightened range must not make an old project unopenable -- same rule
            // as the other load-time degradations, reported through loadWarnings).
            for (auto& d : out.devices) {
                const DeviceTypeInfo* t = FindDeviceType(d.typeId);
                if (t == nullptr || !d.params.is_object()) continue;
                const size_t before = out.loadWarnings.size();
                NormalizeDeviceParams(*t, d.params, &out.loadWarnings);
                for (size_t k = before; k < out.loadWarnings.size(); ++k)
                    out.loadWarnings[k] =
                        "设备「" + TrimAscii(d.name) + "」" + out.loadWarnings[k];
            }
            std::string why;
            if (!out.activeDevice.empty()) {
                bool found = false;
                for (const auto& d : out.devices) {
                    if (TrimAscii(d.name) == out.activeDevice) {
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    err = "ldproj.activeDevice: 「" + out.activeDevice + "」不在设备表里";
                    return false;
                }
            }
            if (!ValidateDevices(out.devices, out.activeDevice, why)) {
                err = "ldproj.devices: " + why;
                return false;
            }
        } else if (!out.activeDevice.empty()) {
            err = "ldproj.activeDevice: 没有设备表却指定了活动设备";
            return false;
        }
    }

    // Applications (optional; absent = one default application whose program is the
    // root fields of this file). The loaded application carries no snapshot; every other
    // application must carry one -- a missing snapshot would mean "switching to it
    // wipes the program", so it is rejected instead of being replaced by an empty one.
    if (j.contains("activeApplication") && !j.at("activeApplication").is_null()) {
        if (!j.at("activeApplication").is_string()) {
            err = "ldproj.activeApplication: must be string";
            return false;
        }
        out.activeApplication = TrimAscii(j.at("activeApplication").get<std::string>());
    }
    if (j.contains("applications") && !j.at("applications").is_null()) {
        const nlohmann::json& arr = j.at("applications");
        if (!arr.is_array()) { err = "ldproj.applications: must be array"; return false; }
        for (size_t i = 0; i < arr.size(); ++i) {
            const std::string where = "ldproj.applications[" + std::to_string(i) + "]";
            if (!arr[i].is_object()) { err = where + ": must be object"; return false; }
            const nlohmann::json& aj = arr[i];
            ApplicationInstance app;
            if (!ReadString(aj, "name", "", app.name, where, err)) return false;
            app.name = TrimAscii(app.name);
            if (app.name.empty()) { err = where + ": 应用名不能为空"; return false; }
            if (aj.contains("program") && !aj.at("program").is_null()) {
                if (!aj.at("program").is_object()) {
                    err = where + ".program: must be object";
                    return false;
                }
                app.program = aj.at("program");
            }
            if (FindApplicationIndex(out.applications, app.name) >= 0) {
                err = where + ": 应用名「" + app.name + "」重了";
                return false;
            }
            out.applications.push_back(std::move(app));
        }
        if (!out.applications.empty()) {
            if (!out.activeApplication.empty() &&
                FindApplicationIndex(out.applications, out.activeApplication) < 0) {
                err = "ldproj.activeApplication: 「" + out.activeApplication + "」不在应用表里";
                return false;
            }
            const int active = EffectiveActiveApplicationIndex(out);
            for (size_t i = 0; i < out.applications.size(); ++i) {
                const bool loaded = static_cast<int>(i) == active;
                if (loaded && !out.applications[i].IsLoaded()) {
                    err = "ldproj.applications: 活动应用「" + out.applications[i].name +
                          "」不应带程序快照（程序只在根字段里存一份）";
                    return false;
                }
                if (!loaded && !out.applications[i].program.is_object()) {
                    err = "ldproj.applications: 应用「" + out.applications[i].name +
                          "」没有程序快照";
                    return false;
                }
            }
            out.activeApplication = out.applications[static_cast<size_t>(active)].name;
        }
    } else if (!out.activeApplication.empty()) {
        err = "ldproj.activeApplication: 没有应用表却指定了活动应用";
        return false;
    }

    // 报警类表（可选；缺省 = 用内建三档）。类是对象而不是枚举，所以老工程里没有这张
    // 表也能读 —— 报警条目上的 "class" 名字按大小写不敏感指到内建档上。
    if (j.contains("alarmClasses") && !j.at("alarmClasses").is_null()) {
        const nlohmann::json& arr = j.at("alarmClasses");
        if (!arr.is_array()) { err = "ldproj.alarmClasses: must be array"; return false; }
        out.alarms.classes.clear();
        for (size_t i = 0; i < arr.size(); ++i) {
            const std::string p = "ldproj.alarmClasses[" + std::to_string(i) + "]";
            if (!arr[i].is_object()) { err = p + ": must be object"; return false; }
            const nlohmann::json& cj = arr[i];
            AlarmClassDef c;
            if (!ReadString(cj, "name", "", c.name, p, err)) return false;
            if (!ReadInt(cj, "priority", 100, c.priority, p, err)) return false;
            ReadOptBool(cj, "archiving", c.archiving);
            if (cj.contains("ack")) {
                if (!cj.at("ack").is_string() ||
                    !AlarmAckMethodFromName(cj.at("ack").get<std::string>(), c.ack)) {
                    err = p + ".ack: unknown acknowledge method";
                    return false;
                }
            }
            ReadOptBool(cj, "acknowledgeSeparately", c.acknowledgeSeparately);
            ReadOptStr(cj, "minAckGroup", c.minAckGroup);
            if (cj.contains("displayOptions") && !cj.at("displayOptions").is_null()) {
                const auto& darr = cj.at("displayOptions");
                if (!darr.is_array()) { err = p + ".displayOptions: must be array"; return false; }
                for (size_t di = 0; di < darr.size(); ++di) {
                    const std::string dp = p + ".displayOptions[" + std::to_string(di) + "]";
                    if (!darr[di].is_object()) { err = dp + ": must be object"; return false; }
                    AlarmDisplayOption d;
                    if (!ReadString(darr[di], "state", "", d.state, dp, err)) return false;
                    ReadOptStr(darr[di], "fgColor", d.fgColor);
                    ReadOptStr(darr[di], "bgColor", d.bgColor);
                    ReadOptStr(darr[di], "fontName", d.fontName);
                    if (!ReadInt(darr[di], "fontSize", 0, d.fontSize, dp, err)) return false;
                    ReadOptBool(darr[di], "bold", d.bold);
                    ReadOptBool(darr[di], "italic", d.italic);
                    ReadOptStr(darr[di], "bitmap", d.bitmap);
                    ReadOptBool(darr[di], "transparent", d.transparent);
                    ReadOptStr(darr[di], "transparentColor", d.transparentColor);
                    c.displayOptions.push_back(std::move(d));
                }
            }
            if (cj.contains("notificationActions") && !cj.at("notificationActions").is_null()) {
                const auto& narr = cj.at("notificationActions");
                if (!narr.is_array()) { err = p + ".notificationActions: must be array"; return false; }
                for (size_t ni = 0; ni < narr.size(); ++ni) {
                    const std::string np = p + ".notificationActions[" + std::to_string(ni) + "]";
                    if (!narr[ni].is_object()) { err = np + ": must be object"; return false; }
                    AlarmNotificationAction na;
                    if (!ReadString(narr[ni], "type", "", na.type, np, err)) return false;
                    if (!ReadString(narr[ni], "target", "", na.target, np, err)) return false;
                    ReadOptStr(narr[ni], "value", na.value);
                    ReadOptStr(narr[ni], "deactivation", na.deactivation);
                    if (narr[ni].contains("transitions") && !narr[ni].at("transitions").is_null()) {
                        const auto& trs = narr[ni].at("transitions");
                        if (!trs.is_array()) { err = np + ".transitions: must be array"; return false; }
                        for (size_t ti = 0; ti < trs.size(); ++ti) {
                            if (!trs[ti].is_string()) {
                                err = np + ".transitions[" + std::to_string(ti) + "]: must be string";
                                return false;
                            }
                            na.transitions.push_back(trs[ti].get<std::string>());
                        }
                    }
                    c.notificationActions.push_back(std::move(na));
                }
            }
            out.alarms.classes.push_back(std::move(c));
        }
    }

    // 报警存储容量（可选；缺省 = 默认档 500 条）。限制方式的名字是磁盘契约，写错整份拒。
    // 一份解析同时服务项目缺省档与具名存储对象 —— 两处各写一遍必然分叉。
    auto readStorage = [&err](const nlohmann::json& sj, const std::string& p,
                              AlarmStorageConfig& s) -> bool {
        if (!sj.is_object()) { err = p + ": must be object"; return false; }
        if (sj.contains("limit")) {
            if (!sj.at("limit").is_string() ||
                !AlarmStorageLimitFromName(sj.at("limit").get<std::string>(), s.limit)) {
                err = p + ".limit: unknown limit type";
                return false;
            }
        }
        auto readU64 = [&err, &sj, &p](const char* key, unsigned long long& out) -> bool {
            if (!sj.contains(key) || sj.at(key).is_null()) return true;
            const auto& v = sj.at(key);
            if (!v.is_number_integer()) {
                err = p + "." + key + ": must be integer";
                return false;
            }
            const long long n = v.get<long long>();
            if (n < 0) {
                err = p + "." + key + ": must not be negative";
                return false;
            }
            out = static_cast<unsigned long long>(n);
            return true;
        };
        if (!readU64("count", s.count)) return false;
        if (!readU64("sizeKb", s.sizeKb)) return false;
        ReadOptStr(sj, "path", s.path);
        ReadOptStr(sj, "subdirectory", s.subdirectory);
        if (sj.contains("stopWhenFull") && sj.at("stopWhenFull").is_boolean())
            s.stopWhenFull = sj.at("stopWhenFull").get<bool>();
        std::string why;
        if (!ValidateAlarmStorage(s, why)) {
            err = p + ": " + why;
            return false;
        }
        return true;
    };
    if (j.contains("alarmStorage") && !j.at("alarmStorage").is_null()) {
        AlarmStorageConfig s;
        if (!readStorage(j.at("alarmStorage"), "ldproj.alarmStorage", s)) return false;
        out.alarms.storage = s;
    }
    // One reader for "a text list", shared by a group's embedded list and a named object.
    auto readTextList = [&err](const nlohmann::json& tl, const std::string& tp,
                               AlarmTextList& out) -> bool {
        if (!tl.is_object()) { err = tp + ": must be object"; return false; }
        if (!ReadString(tl, "defaultLanguage", "", out.defaultLanguage, tp, err))
            return false;
        if (tl.contains("languages")) {
            const auto& langs = tl.at("languages");
            if (!langs.is_array()) { err = tp + ".languages: must be array"; return false; }
            for (std::size_t li = 0; li < langs.size(); ++li) {
                if (!langs[li].is_string()) {
                    err = tp + ".languages[" + std::to_string(li) + "]: must be string";
                    return false;
                }
                out.languages.push_back(langs[li].get<std::string>());
            }
        }
        if (tl.contains("rows")) {
            const auto& rows = tl.at("rows");
            if (!rows.is_array()) { err = tp + ".rows: must be array"; return false; }
            for (std::size_t ri = 0; ri < rows.size(); ++ri) {
                const std::string rp = tp + ".rows[" + std::to_string(ri) + "]";
                if (!rows[ri].is_object()) { err = rp + ": must be object"; return false; }
                AlarmTextListRow r;
                if (!ReadString(rows[ri], "id", "", r.id, rp, err)) return false;
                ReadOptStr(rows[ri], "text", r.text);
                if (rows[ri].contains("texts")) {
                    const auto& texts = rows[ri].at("texts");
                    if (!texts.is_array()) { err = rp + ".texts: must be array"; return false; }
                    for (std::size_t ti = 0; ti < texts.size(); ++ti) {
                        if (!texts[ti].is_string()) {
                            err = rp + ".texts[" + std::to_string(ti) + "]: must be string";
                            return false;
                        }
                        r.texts.push_back(texts[ti].get<std::string>());
                    }
                }
                out.rows.push_back(std::move(r));
            }
        }
        return true;
    };

    // 具名存储对象（对侧每个组引一个 AlarmStorage；本工程把它做成容量档位的具名集合）
    if (j.contains("alarmStorages") && !j.at("alarmStorages").is_null()) {
        const nlohmann::json& arr = j.at("alarmStorages");
        if (!arr.is_array()) { err = "ldproj.alarmStorages: must be array"; return false; }
        out.alarms.storages.clear();
        for (size_t i = 0; i < arr.size(); ++i) {
            const std::string p = "ldproj.alarmStorages[" + std::to_string(i) + "]";
            if (!arr[i].is_object()) { err = p + ": must be object"; return false; }
            AlarmStorageObject obj;
            if (!ReadString(arr[i], "name", "", obj.name, p, err)) return false;
            if (!readStorage(arr[i], p, obj.config)) return false;
            out.alarms.storages.push_back(std::move(obj));
        }
    }
    // 共享文本列表对象（组用 textListRef 引用；内嵌与引用并存由 ValidateAlarms 拒绝）
    if (j.contains("alarmTextLists") && !j.at("alarmTextLists").is_null()) {
        const nlohmann::json& arr = j.at("alarmTextLists");
        if (!arr.is_array()) { err = "ldproj.alarmTextLists: must be array"; return false; }
        out.alarms.textLists.clear();
        for (size_t i = 0; i < arr.size(); ++i) {
            const std::string p = "ldproj.alarmTextLists[" + std::to_string(i) + "]";
            if (!arr[i].is_object()) { err = p + ": must be object"; return false; }
            AlarmTextListObject obj;
            if (!ReadString(arr[i], "name", "", obj.name, p, err)) return false;
            if (!readTextList(arr[i], p, obj.list)) return false;
            out.alarms.textLists.push_back(std::move(obj));
        }
    }

    auto parseAlarmRow = [&err](const nlohmann::json& aj, const std::string& p,
                                AlarmDef& a) -> bool {
        if (!aj.is_object()) { err = p + ": must be object"; return false; }
        if (!ReadString(aj, "name", "", a.name, p, err)) return false;
        if (!ReadString(aj, "var", "", a.var, p, err)) return false;
        ReadOptStr(aj, "message", a.message);
        ReadOptStr(aj, "higherPrio", a.higherPrioName);
        ReadOptStr(aj, "deactivation", a.deactivation);
        ReadOptBool(aj, "enabled", a.enabled);
        if (aj.contains("kind")) {
            if (!aj.at("kind").is_string() ||
                !AlarmKindFromName(aj.at("kind").get<std::string>(), a.kind)) {
                err = p + ".kind: unknown alarm kind";
                return false;
            }
        }
        if (aj.contains("class"))
            ReadOptStr(aj, "class", a.className);
        if (!ReadDouble(aj, "limit", 0.0, a.limit, p, err)) return false;
        if (!ReadDouble(aj, "limitHigh", 0.0, a.limitHigh, p, err)) return false;
        ReadOptStr(aj, "limitOp", a.limitOp);
        ReadOptStr(aj, "limitHighOp", a.limitHighOp);
        if (!ReadDouble(aj, "deadband", 0.0, a.deadband, p, err)) return false;
        if (!ReadInt(aj, "delayMs", 0, a.delayMs, p, err)) return false;
        if (!ReadInt(aj, "minPendingTimeMs", 0, a.minPendingTimeMs, p, err)) return false;
        if (aj.contains("latchVars") && !aj.at("latchVars").is_null()) {
            const auto& larr = aj.at("latchVars");
            if (!larr.is_array()) { err = p + ".latchVars: must be array"; return false; }
            for (size_t li = 0; li < larr.size(); ++li) {
                if (!larr[li].is_string()) {
                    err = p + ".latchVars[" + std::to_string(li) + "]: must be string";
                    return false;
                }
                a.latchVars.push_back(larr[li].get<std::string>());
            }
        }
        return true;
    };

    // 报警组：容器。行写在组里（`alarmGroups[i].alarms`）。
    if (j.contains("alarmGroups") && !j.at("alarmGroups").is_null()) {
        const nlohmann::json& arr = j.at("alarmGroups");
        if (!arr.is_array()) { err = "ldproj.alarmGroups: must be array"; return false; }
        out.alarms.groups.clear();
        for (size_t i = 0; i < arr.size(); ++i) {
            const std::string p = "ldproj.alarmGroups[" + std::to_string(i) + "]";
            if (!arr[i].is_object()) { err = p + ": must be object"; return false; }
            AlarmGroupDef g;
            if (!ReadString(arr[i], "name", "", g.name, p, err)) return false;
            ReadOptStr(arr[i], "deactivation", g.deactivation);
            if (arr[i].contains("textList") && !arr[i].at("textList").is_null()) {
                if (!readTextList(arr[i].at("textList"), p + ".textList", g.textList))
                    return false;
            }
            ReadOptStr(arr[i], "textListRef", g.textListName);
            ReadOptStr(arr[i], "storageRef", g.storageName);
            if (arr[i].contains("alarms")) {
                if (!arr[i].at("alarms").is_array()) {
                    err = p + ".alarms: must be array";
                    return false;
                }
                const nlohmann::json& rows = arr[i].at("alarms");
                for (size_t k = 0; k < rows.size(); ++k) {
                    AlarmDef a;
                    if (!parseAlarmRow(rows[k], p + ".alarms[" + std::to_string(k) + "]", a))
                        return false;
                    g.alarms.push_back(std::move(a));
                }
            }
            out.alarms.groups.push_back(std::move(g));
        }
    }

    // 顶层 `alarms` = 未分组的行。两种旧写法也要读得回来：
    //   · 批 AN 那一代：行上带 `group` 字段 → 归进同名组（组不存在就拒绝，静默丢掉
    //     等于替用户改了归属）；
    //   · 更早的工程：没有组表也没有 group → 原样留在未分组里。
    if (j.contains("alarms") && !j.at("alarms").is_null()) {
        const nlohmann::json& arr = j.at("alarms");
        if (!arr.is_array()) { err = "ldproj.alarms: must be array"; return false; }
        out.alarms.ungrouped.clear();
        for (size_t i = 0; i < arr.size(); ++i) {
            const std::string p = "ldproj.alarms[" + std::to_string(i) + "]";
            AlarmDef a;
            if (!parseAlarmRow(arr[i], p, a)) return false;
            std::string legacyGroup;
            ReadOptStr(arr[i], "group", legacyGroup);
            if (!TrimAscii(legacyGroup).empty()) {
                const std::string want = LowerAscii(TrimAscii(legacyGroup));
                AlarmGroupDef* target = nullptr;
                for (auto& g : out.alarms.groups)
                    if (LowerAscii(TrimAscii(g.name)) == want) target = &g;
                if (target == nullptr) {
                    err = p + ".group: 报警组「" + TrimAscii(legacyGroup) + "」不存在";
                    return false;
                }
                target->alarms.push_back(std::move(a));
                continue;
            }
            out.alarms.ungrouped.push_back(std::move(a));
        }
    }
    // Validate once after both containers are read. Doing it inside the top-level `alarms`
    // branch skipped projects that only had `alarmGroups` (their group expressions were
    // never checked).
    {
        std::string why;
        if (!ValidateAlarms(out.alarms, why)) {
            err = "ldproj.alarms: " + why;
            return false;
        }
    }

    // Recipes (optional). A group is a recipe definition: a shared parameter list plus
    // recipes (value sets). Old projects have a flat `items` list and no groups; they
    // load as one group named "Recipes" whose parameters are the union of their
    // variables (first-seen order), so no value is lost. A dangling activeGroup/active
    // is a stale pointer: clear it and record one load warning instead of rejecting the
    // whole project (the table itself is fine).
    if (j.contains("recipes") && !j.at("recipes").is_null()) {
        const nlohmann::json& rj = j.at("recipes");
        if (!rj.is_object()) { err = "ldproj.recipes: must be object"; return false; }
        out.recipes = RecipeConfig{};
        if (!ReadString(rj, "activeGroup", "", out.recipes.activeGroup, "ldproj.recipes",
                        err))
            return false;
        if (!ReadString(rj, "active", "", out.recipes.active, "ldproj.recipes", err))
            return false;
        std::string rangePolicy;
        if (!ReadString(rj, "rangePolicy", "writeAsIs", rangePolicy, "ldproj.recipes",
                        err))
            return false;
        if (!RecipeRangePolicyFromName(rangePolicy, out.recipes.rangePolicy)) {
            err = "ldproj.recipes.rangePolicy: unknown value \"" + rangePolicy +
                  "\" (writeAsIs / clampToLimit / blockWrite)";
            return false;
        }
        if (rj.contains("autoActivateOnDownload")) {
            if (!rj.at("autoActivateOnDownload").is_boolean()) {
                err = "ldproj.recipes.autoActivateOnDownload: must be bool";
                return false;
            }
            out.recipes.autoActivateOnDownload = rj.at("autoActivateOnDownload").get<bool>();
        }
        const bool hasGroups = rj.contains("groups") && !rj.at("groups").is_null();
        const bool hasLegacyItems = rj.contains("items") && !rj.at("items").is_null();
        if (hasGroups && hasLegacyItems) {
            err = "ldproj.recipes: groups and items cannot both be present";
            return false;
        }
        auto readRecipeItems = [&](const nlohmann::json& items, const std::string& base,
                                   std::vector<RecipeDef>& dest) -> bool {
            if (!items.is_array()) {
                err = base + ": must be array";
                return false;
            }
            for (size_t i = 0; i < items.size(); ++i) {
                const std::string p = base + "[" + std::to_string(i) + "]";
                if (!items[i].is_object()) { err = p + ": must be object"; return false; }
                const nlohmann::json& rji = items[i];
                RecipeDef r;
                if (!ReadString(rji, "name", "", r.name, p, err)) return false;
                ReadOptStr(rji, "comment", r.comment);
                if (rji.contains("values")) {
                    if (!rji.at("values").is_array()) {
                        err = p + ".values: must be array";
                        return false;
                    }
                    for (const auto& v : rji.at("values")) {
                        if (!v.is_object()) {
                            err = p + ".values: must be objects";
                            return false;
                        }
                        RecipeValue rv;
                        ReadOptStr(v, "var", rv.var);
                        ReadOptStr(v, "value", rv.value);
                        r.values.push_back(std::move(rv));
                    }
                }
                dest.push_back(std::move(r));
            }
            return true;
        };
        if (hasGroups) {
            const nlohmann::json& groups = rj.at("groups");
            if (!groups.is_array()) {
                err = "ldproj.recipes.groups: must be array";
                return false;
            }
            for (size_t i = 0; i < groups.size(); ++i) {
                const std::string p =
                    "ldproj.recipes.groups[" + std::to_string(i) + "]";
                if (!groups[i].is_object()) { err = p + ": must be object"; return false; }
                const nlohmann::json& gj = groups[i];
                RecipeGroup g;
                if (!ReadString(gj, "name", "", g.name, p, err)) return false;
                ReadOptStr(gj, "storagePath", g.storagePath);
                if (gj.contains("fileExtension") && gj.at("fileExtension").is_string()) {
                    const std::string ext = gj.at("fileExtension").get<std::string>();
                    if (!ext.empty()) g.fileExtension = ext;
                }
                if (gj.contains("autoSave") && gj.at("autoSave").is_boolean())
                    g.autoSave = gj.at("autoSave").get<bool>();
                if (gj.contains("overwriteExisting") && gj.at("overwriteExisting").is_boolean())
                    g.overwriteExisting = gj.at("overwriteExisting").get<bool>();
                if (gj.contains("params") && !gj.at("params").is_null()) {
                    if (!gj.at("params").is_array()) {
                        err = p + ".params: must be array";
                        return false;
                    }
                    for (size_t k = 0; k < gj.at("params").size(); ++k) {
                        const std::string pp =
                            p + ".params[" + std::to_string(k) + "]";
                        const nlohmann::json& pj = gj.at("params")[k];
                        if (!pj.is_object()) { err = pp + ": must be object"; return false; }
                        RecipeParam param;
                        ReadOptStr(pj, "var", param.var);
                        ReadOptStr(pj, "comment", param.comment);
                        ReadOptStr(pj, "min", param.min);
                        ReadOptStr(pj, "max", param.max);
                        ReadOptStr(pj, "type", param.type);
                        g.params.push_back(std::move(param));
                    }
                }
                if (gj.contains("items") && !gj.at("items").is_null() &&
                    !readRecipeItems(gj.at("items"), p + ".items", g.recipes))
                    return false;
                out.recipes.groups.push_back(std::move(g));
            }
        } else if (hasLegacyItems) {
            RecipeGroup g;
            g.name = "Recipes";   // the pre-group format had no group name
            if (!readRecipeItems(rj.at("items"), "ldproj.recipes.items", g.recipes))
                return false;
            std::set<std::string> seen;
            for (const RecipeDef& r : g.recipes) {
                for (const RecipeValue& v : r.values) {
                    const std::string name = TrimAscii(v.var);
                    if (name.empty()) continue;
                    if (seen.insert(LowerAscii(name)).second)
                        g.params.push_back(RecipeParam{name, ""});
                }
            }
            out.recipes.groups.push_back(std::move(g));
            if (!out.recipes.active.empty()) {
                const RecipeGroup& legacy = out.recipes.groups.front();
                if (FindRecipeIndex(legacy, out.recipes.active) >= 0) {
                    out.recipes.activeGroup = legacy.name;
                } else {
                    out.loadWarnings.push_back("ldproj.recipes.active: 配方「" +
                                               out.recipes.active +
                                               "」已不存在，已清空当前配方");
                    out.recipes.active.clear();
                }
            }
        }
        // Validate the table itself first, then treat dangling selections as stale
        // pointers (clear + warning) instead of rejecting the whole project.
        RecipeConfig tableOnly = out.recipes;
        tableOnly.activeGroup.clear();
        tableOnly.active.clear();
        std::string why;
        if (!ValidateRecipes(tableOnly, why)) {
            err = "ldproj.recipes: " + why;
            return false;
        }
        if (!out.recipes.activeGroup.empty() &&
            FindRecipeGroupIndex(out.recipes, out.recipes.activeGroup) < 0) {
            out.loadWarnings.push_back("ldproj.recipes.activeGroup: 配方组「" +
                                       out.recipes.activeGroup +
                                       "」已不存在，已清空当前配方组");
            out.recipes.activeGroup.clear();
            out.recipes.active.clear();
        } else if (out.recipes.activeGroup.empty() && !out.recipes.active.empty()) {
            out.loadWarnings.push_back("ldproj.recipes.active: 当前配方「" +
                                       out.recipes.active +
                                       "」没有配方组，已清空当前配方");
            out.recipes.active.clear();
        } else if (!out.recipes.activeGroup.empty() && !out.recipes.active.empty()) {
            const int gi = FindRecipeGroupIndex(out.recipes, out.recipes.activeGroup);
            const RecipeGroup& g = out.recipes.groups[std::size_t(gi)];
            if (FindRecipeIndex(g, out.recipes.active) < 0) {
                out.loadWarnings.push_back("ldproj.recipes.active: 配方「" +
                                           out.recipes.active +
                                           "」已不存在，已清空当前配方");
                out.recipes.active.clear();
            }
        }
    }

    // Visualization (optional; absent = no pages). Elements are checked for bounds/range
    // only, not for whether the variable is declared - a page may be drawn before the
    // variable exists, and the compiler names undeclared operands anyway.
    // 图片表先读：页面的背景图与图片元素都要按名字查表（校验与绘制都依赖它）。
    // 名字/数据形状在这里只做"能落盘"的检查，能不能解码成图像是 editor 的事 ——
    // common 层不依赖 Qt。
    if (j.contains("visuImages") && !j.at("visuImages").is_null()) {
        const nlohmann::json& imgs = j.at("visuImages");
        if (!imgs.is_array()) { err = "ldproj.visuImages: must be array"; return false; }
        out.visualizations.images.clear();
        for (size_t i = 0; i < imgs.size(); ++i) {
            const std::string p = "ldproj.visuImages[" + std::to_string(i) + "]";
            if (!imgs[i].is_object()) { err = p + ": must be object"; return false; }
            HmiImage img;
            if (!ReadString(imgs[i], "name", "", img.name, p, err)) return false;
            img.name = TrimAscii(img.name);
            std::string whyName;
            if (!ValidateHmiImageName(img.name, whyName)) {
                err = p + ".name: " + whyName;
                return false;
            }
            if (!ReadString(imgs[i], "data", "", img.data, p, err)) return false;
            if (!IsHmiImageBase64(img.data)) {
                err = p + ".data: 不是合法的 base64";
                return false;
            }
            if (!ReadInt(imgs[i], "w", 0, img.w, p, err)) return false;
            if (!ReadInt(imgs[i], "h", 0, img.h, p, err)) return false;
            if (img.w < 0 || img.h < 0 || img.w > 65535 || img.h > 65535) {
                err = p + ": 宽高无效";
                return false;
            }
            out.visualizations.images.push_back(std::move(img));
        }
    }

    if (j.contains("visualizations") && !j.at("visualizations").is_null()) {
        const nlohmann::json& pages = j.at("visualizations");
        if (!pages.is_array()) {
            err = "ldproj.visualizations: must be array";
            return false;
        }
        out.visualizations.pages.clear();
        for (size_t i = 0; i < pages.size(); ++i) {
            const std::string p = "ldproj.visualizations[" + std::to_string(i) + "]";
            if (!pages[i].is_object()) { err = p + ": must be object"; return false; }
            const nlohmann::json& pj = pages[i];
            HmiPage page;
            if (!ReadString(pj, "name", "Main", page.name, p, err)) return false;
            if (!ReadInt(pj, "width", 800, page.width, p, err)) return false;
            if (!ReadInt(pj, "height", 480, page.height, p, err)) return false;
            ReadOptStr(pj, "background", page.background);
            ReadOptStr(pj, "background2", page.background2);
            if (!ReadInt(pj, "gradient", 0, page.gradient, p, err)) return false;
            if (pj.contains("showGrid") && !pj.at("showGrid").is_null()) {
                if (!pj.at("showGrid").is_boolean()) {
                    err = p + ".showGrid: must be bool";
                    return false;
                }
                page.showGrid = pj.at("showGrid").get<bool>();
            }
            if (!ReadInt(pj, "gridSize", 20, page.gridSize, p, err)) return false;
            ReadOptStr(pj, "backgroundImage", page.backgroundImage);
            if (pj.contains("backgroundImageMode") &&
                !pj.at("backgroundImageMode").is_null()) {
                if (!pj.at("backgroundImageMode").is_string()) {
                    err = p + ".backgroundImageMode: must be string";
                    return false;
                }
                HmiImageMode mode = HmiImageMode::Stretch;
                if (!HmiImageModeFromName(
                        pj.at("backgroundImageMode").get<std::string>(), mode)) {
                    err = p + ".backgroundImageMode: unknown mode";
                    return false;
                }
                page.backgroundImageMode = static_cast<int>(mode);
            }
            ReadOptStr(pj, "language", page.language);
            if (pj.contains("elements")) {
                if (!pj.at("elements").is_array()) {
                    err = p + ".elements: must be array";
                    return false;
                }
                for (const auto& e : pj.at("elements")) {
                    if (!e.is_object()) { err = p + ".elements: must be objects"; return false; }
                    HmiElement el;
                    if (e.contains("type")) {
                        if (!e.at("type").is_string() ||
                            !HmiElementTypeFromName(e.at("type").get<std::string>(), el.type)) {
                            err = p + ".elements.type: unknown element type";
                            return false;
                        }
                    }
                    if (!ReadInt(e, "x", 0, el.x, p, err)) return false;
                    if (!ReadInt(e, "y", 0, el.y, p, err)) return false;
                    if (!ReadInt(e, "w", 120, el.w, p, err)) return false;
                    if (!ReadInt(e, "h", 40, el.h, p, err)) return false;
                    if (!ReadDouble(e, "min", 0.0, el.min, p, err)) return false;
                    if (!ReadDouble(e, "max", 100.0, el.max, p, err)) return false;
                    if (!ReadInt(e, "color", 0, el.color, p, err)) return false;
                    if (!ReadInt(e, "z", 0, el.z, p, err)) return false;
                    if (!ReadInt(e, "rotation", 0, el.rotation, p, err)) return false;
                    if (e.contains("locked") && !e.at("locked").is_null()) {
                        if (!e.at("locked").is_boolean()) {
                            err = p + ".elements.locked: must be bool";
                            return false;
                        }
                        el.locked = e.at("locked").get<bool>();
                    }
                    ReadOptStr(e, "groupId", el.groupId);
                    ReadOptStr(e, "invisibleVar", el.invisibleVar);
                    ReadOptStr(e, "colorVar", el.colorVar);
                    ReadOptStr(e, "disableVar", el.disableVar);
                    ReadOptStr(e, "xOffsetVar", el.xOffsetVar);
                    ReadOptStr(e, "yOffsetVar", el.yOffsetVar);
                    if (e.contains("fontSize") && e.at("fontSize").is_number_integer()) {
                        el.fontSize = e.at("fontSize").get<int>();
                    }
                    if (e.contains("fontBold") && e.at("fontBold").is_boolean()) {
                        el.fontBold = e.at("fontBold").get<bool>();
                    }
                    if (e.contains("textAlign") && e.at("textAlign").is_number_integer()) {
                        el.textAlign = std::clamp(e.at("textAlign").get<int>(), 0, 3);
                    }
                    ReadOptStr(e, "tooltip", el.tooltip);
                    ReadOptStr(e, "format", el.format);
                    ReadOptStr(e, "fgColor", el.fgColor);
                    ReadOptStr(e, "bgColor", el.bgColor);
                    if (e.contains("borderWidth") && e.at("borderWidth").is_number_integer()) {
                        el.borderWidth = std::clamp(e.at("borderWidth").get<int>(), 0, 12);
                    }
                    if (e.contains("borderStyle") && e.at("borderStyle").is_number_integer()) {
                        el.borderStyle = std::clamp(e.at("borderStyle").get<int>(), 0, 2);
                    }
                    if (e.contains("cornerRadius") && e.at("cornerRadius").is_number_integer()) {
                        el.cornerRadius = std::clamp(e.at("cornerRadius").get<int>(), 0, 40);
                    }
                    ReadOptStr(e, "text", el.text);
                    ReadOptStr(e, "var", el.var);
                    ReadOptStr(e, "page", el.page);
                    ReadOptStr(e, "image", el.image);
                    ReadOptStr(e, "imagePressed", el.imagePressed);
                    ReadOptStr(e, "blinkVar", el.blinkVar);
                    if (e.contains("imageMode") && !e.at("imageMode").is_null()) {
                        if (!e.at("imageMode").is_string()) {
                            err = p + ".elements.imageMode: must be string";
                            return false;
                        }
                        HmiImageMode mode = HmiImageMode::Stretch;
                        if (!HmiImageModeFromName(e.at("imageMode").get<std::string>(),
                                                  mode)) {
                            err = p + ".elements.imageMode: unknown mode";
                            return false;
                        }
                        el.imageMode = static_cast<int>(mode);
                    }
                    if (e.contains("buttonToggle") && !e.at("buttonToggle").is_null()) {
                        if (!e.at("buttonToggle").is_boolean()) {
                            err = p + ".elements.buttonToggle: must be bool";
                            return false;
                        }
                        el.buttonToggle = e.at("buttonToggle").get<bool>();
                    }
                    if (!ReadInt(e, "trendWindow", 60, el.trendWindow, p, err)) return false;
                    if (e.contains("trendVars") && e.at("trendVars").is_array()) {
                        for (const auto& tv : e.at("trendVars"))
                            if (tv.is_string() && !tv.get<std::string>().empty())
                                el.trendVars.push_back(tv.get<std::string>());
                    }
                    if (!ReadString(e, "alarmFilter", "__All", el.alarmFilter, p, err))
                        return false;
                    if (e.contains("alarmHistory") && !e.at("alarmHistory").is_null()) {
                        if (!e.at("alarmHistory").is_boolean()) {
                            err = p + ".elements.alarmHistory: must be bool";
                            return false;
                        }
                        el.alarmHistory = e.at("alarmHistory").get<bool>();
                    }
                    if (e.contains("bannerCriterion") &&
                        !e.at("bannerCriterion").is_null()) {
                        if (!e.at("bannerCriterion").is_string() ||
                            !HmiAlarmBannerCriterionFromName(
                                e.at("bannerCriterion").get<std::string>(),
                                el.bannerCriterion)) {
                            err = p + ".elements.bannerCriterion: unknown criterion";
                            return false;
                        }
                    }
                    const std::string colsPath = p + ".elements.alarmColumns";
                    if (e.contains("alarmColumns") && !e.at("alarmColumns").is_null()) {
                        if (!e.at("alarmColumns").is_array()) {
                            err = colsPath + ": must be array";
                            return false;
                        }
                        for (const auto& c : e.at("alarmColumns")) {
                            if (!c.is_object()) {
                                err = colsPath + ": must be objects";
                                return false;
                            }
                            HmiAlarmColumn col;
                            if (!c.contains("type") || !c.at("type").is_string() ||
                                !HmiAlarmColumnTypeFromName(
                                    c.at("type").get<std::string>(), col.type)) {
                                err = colsPath + ".type: unknown column type";
                                return false;
                            }
                            ReadOptStr(c, "header", col.header);
                            if (!ReadInt(c, "width", 0, col.width, colsPath, err))
                                return false;
                            if (!ReadInt(c, "align", 0, col.align, colsPath, err))
                                return false;
                            if (!ReadInt(c, "color", -1, col.color, colsPath, err))
                                return false;
                            if (!ReadInt(c, "messageIndex", 2, col.messageIndex, colsPath, err))
                                return false;
                            el.alarmColumns.push_back(std::move(col));
                        }
                    }
                    if (e.contains("alarmClasses") && !e.at("alarmClasses").is_null()) {
                        if (!e.at("alarmClasses").is_array()) {
                            err = p + ".elements.alarmClasses: must be array";
                            return false;
                        }
                        for (const auto& c : e.at("alarmClasses")) {
                            if (!c.is_string()) {
                                err = p + ".elements.alarmClasses: must be strings";
                                return false;
                            }
                            el.alarmClasses.push_back(TrimAscii(c.get<std::string>()));
                        }
                    }
                    if (!ReadInt(e, "alarmPriorityFrom", 0, el.alarmPriorityFrom, p, err))
                        return false;
                    if (!ReadInt(e, "alarmPriorityTo", 255, el.alarmPriorityTo, p, err))
                        return false;
                    ReadOptStr(e, "alarmSortColumnVar", el.alarmSortColumnVar);
                    ReadOptStr(e, "alarmSortDirVar", el.alarmSortDirVar);
                    // 显示属性（只对报警表有意义，但读侧不按类型拒绝：切换元素类型时
                    // 这些字段留在结构里，和 bannerCriterion 的处理一致）。
                    const auto readFlag = [&](const char* key, bool& dst) {
                        if (!e.contains(key) || e.at(key).is_null()) return true;
                        if (!e.at(key).is_boolean()) {
                            err = p + ".elements." + key + ": must be bool";
                            return false;
                        }
                        dst = e.at(key).get<bool>();
                        return true;
                    };
                    if (!readFlag("showRowHeader", el.showRowHeader)) return false;
                    if (!readFlag("showColumnHeader", el.showColumnHeader)) return false;
                    if (!readFlag("wrapMessages", el.wrapMessages)) return false;
                    if (!ReadInt(e, "rowHeaderWidth", 28, el.rowHeaderWidth, p, err))
                        return false;
                    if (!ReadInt(e, "rowHeight", 20, el.rowHeight, p, err)) return false;
                    if (!ReadInt(e, "scrollBarSize", 0, el.scrollBarSize, p, err))
                        return false;
                    ReadOptStr(e, "dateFormat", el.dateFormat);
                    ReadOptStr(e, "timeFormat", el.timeFormat);
                    page.elements.push_back(std::move(el));
                }
            }
            out.visualizations.pages.push_back(std::move(page));
        }
    }
    // 页面与图片表的联合校验：页面里的 `image` / `backgroundImage` 是否在表里、
    // 图片名是否重复、体积是否越界，都要两边都读完之后才能判。
    {
        std::string why;
        if (!ValidateVisualization(out.visualizations, why)) {
            err = "ldproj.visualizations: " + why;
            return false;
        }
    }

    // Trace objects (optional). Two shapes are accepted on read:
    //   legacy  "trace":  { ... }                -> one object named "Trace"
    //   current "traces": [ {name, ...}, ... ]   -> the named list
    // Both at once is ambiguous (which one wins?), so it is refused instead of guessed.
    // A trigger condition without a trigger variable is normalized to "none" (the runtime
    // does the same when the config is pushed); everything else out of range is refused by
    // name at load instead of being silently changed.
    {
        const bool hasLegacy = j.contains("trace") && !j.at("trace").is_null();
        const bool hasList = j.contains("traces") && !j.at("traces").is_null();
        if (hasLegacy && hasList) {
            err = "ldproj: 不能同时出现 trace 与 traces";
            return false;
        }
        auto readTraceObject = [&](const nlohmann::json& tj, const std::string& p,
                                   TraceSettings& out) -> bool {
            if (!tj.is_object()) {
                err = p + ": must be object";
                return false;
            }
            if (!ReadString(tj, "name", "Trace", out.name, p, err)) return false;
            out.name = TrimAscii(out.name);
            if (out.name.empty()) out.name = "Trace";
            if (!ReadString(tj, "task", "", out.task, p, err)) return false;
            out.task = TrimAscii(out.task);
            if (tj.contains("vars")) {
                if (!tj.at("vars").is_array()) {
                    err = p + ".vars: must be array";
                    return false;
                }
                for (const auto& v : tj.at("vars")) {
                    if (!v.is_string()) {
                        err = p + ".vars: must be strings";
                        return false;
                    }
                    out.vars.push_back(TrimAscii(v.get<std::string>()));
                }
            }
            if (!ReadInt(tj, "decimation", 1, out.decimation, p, err)) return false;
            if (!ReadInt(tj, "capacity", 1024, out.capacity, p, err)) return false;
            if (!ReadString(tj, "triggerVar", "", out.triggerVar, p, err)) return false;
            out.triggerVar = TrimAscii(out.triggerVar);
            if (!ReadString(tj, "triggerEdge", "none", out.triggerEdge, p, err))
                return false;
            out.triggerEdge = LowerAscii(TrimAscii(out.triggerEdge));
            if (!ReadString(tj, "triggerExpr", "", out.triggerExpr, p, err)) return false;
            out.triggerExpr = TrimAscii(out.triggerExpr);
            if (!ReadDouble(tj, "triggerLevel", 0.0, out.triggerLevel, p, err))
                return false;
            if (!ReadDouble(tj, "triggerTolerance", 0.0, out.triggerTolerance, p, err))
                return false;
            if (!ReadDouble(tj, "triggerHysteresis", 0.0, out.triggerHysteresis, p, err))
                return false;
            if (!ReadInt(tj, "preTrigger", 0, out.preTrigger, p, err)) return false;
            if (!ReadInt(tj, "postTrigger", 0, out.postTrigger, p, err)) return false;
            if (tj.contains("repeatTrigger") && tj["repeatTrigger"].is_boolean())
                out.repeatTrigger = tj["repeatTrigger"].get<bool>();
            // 没有触发条件 = 没有触发参数：条件归一成 none 的同时，回差也归零
            //（否则"回差只适用于电平或表达式"会把一份本来只是缺了变量的旧文件拒掉）。
            if (out.triggerVar.empty() && out.triggerExpr.empty()) {
                out.triggerEdge = "none";
                out.triggerHysteresis = 0.0;
            }
            return true;
        };

        if (hasLegacy) {
            TraceSettings t;
            if (!readTraceObject(j.at("trace"), "ldproj.trace", t)) return false;
            out.traces.push_back(std::move(t));
        } else if (hasList) {
            if (!j.at("traces").is_array()) {
                err = "ldproj.traces: must be array";
                return false;
            }
            const auto& arr = j.at("traces");
            for (std::size_t i = 0; i < arr.size(); ++i) {
                TraceSettings t;
                if (!readTraceObject(arr[i], "ldproj.traces[" + std::to_string(i) + "]", t))
                    return false;
                out.traces.push_back(std::move(t));
            }
        }
        std::string why;
        if (!ValidateTraces(out.traces, out.tasks, why)) {
            err = "ldproj.traces: " + why;
            return false;
        }
    }

    // 未知顶层键原样保留（回归夹具的 selftest.inputs 等透传段）：以前 FromJson
    // 只认已知键、ToJson 只写已知键，工程经编辑器载入->保存一轮就静默蒸发。
    static const char* const kKnownKeys[] = {
        "format", "ladder", "st", "pous", "pouFolders", "globals", "tasks",
        "stTypes", "config", "libraries", "ir", "ethercat", "io", "network",
        "memory", "edgeMonitor", "localHsio", "symbols", "devices",
        "activeDevice", "applications", "activeApplication",
        "alarms", "alarmClasses", "alarmGroups", "alarmStorage",
        "alarmTextLists", "alarmStorages", "recipes",
        "visualizations", "visuImages", "trace", "traces",
    };
    for (auto it = j.begin(); it != j.end(); ++it) {
        const bool known =
            std::find(std::begin(kKnownKeys), std::end(kKnownKeys), it.key()) !=
            std::end(kKnownKeys);
        if (!known) out.extraKeys[it.key()] = it.value();
    }
    err.clear();
    return true;
}

bool ProjectDoc::LoadFromString(const std::string& text, ProjectDoc& out, std::string& err) {
    nlohmann::json j;
    try {
        j = nlohmann::json::parse(text);
    } catch (const std::exception& e) {
        err = std::string("ldproj: json parse error: ") + e.what();
        return false;
    }
    try {
        return FromJson(j, out, err);
    } catch (const std::exception& e) {
        err = std::string("ldproj: json structure error: ") + e.what();
        return false;
    }
}

bool ProjectDoc::LoadFromFile(const std::string& path, ProjectDoc& out, std::string& err) {
    std::ifstream f(std::filesystem::u8path(path), std::ios::binary);
    if (!f) { err = "cannot open file: " + path; return false; }
    std::ostringstream ss;
    ss << f.rdbuf();
    return LoadFromString(ss.str(), out, err);
}

bool ProjectDoc::SaveToFile(const std::string& path, std::string& err) const {
    std::string text = SaveToString(&err);
    if (!err.empty()) return false;
    namespace fs = std::filesystem;
    const fs::path dst = fs::u8path(path);
    const fs::path tmp = fs::u8path(path + ".tmp");
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) { err = "cannot open file for writing: " + path; return false; }
        f.write(text.data(), static_cast<std::streamsize>(text.size()));
        f.flush();
        if (!f.good()) {
            std::error_code ec;
            fs::remove(tmp, ec);
            err = "write failed: " + path;
            return false;
        }
    }
    std::error_code ec;
    fs::rename(tmp, dst, ec);
    if (ec) {
        // Windows rename fails if dst already exists: fallback to copy_file + remove
        std::error_code ec2;
        fs::copy_file(tmp, dst, fs::copy_options::overwrite_existing, ec2);
        fs::remove(tmp, ec);
        if (ec2) {
            err = "atomic replace failed: " + path + " (" + ec2.message() + ")";
            return false;
        }
    }
    err.clear();
    return true;
}

// ---- 网络组态：协议名单与端口查询 ----
bool SerialPortConfig::Has(const std::string& p) const
{
    return std::find(protocols.begin(), protocols.end(), p) != protocols.end();
}

bool EthernetPortConfig::Has(const std::string& p) const
{
    return std::find(protocols.begin(), protocols.end(), p) != protocols.end();
}

const SerialPortConfig* NetworkConfig::FindSerial(const std::string& portId) const
{
    for (const auto& p : serial)
        if (p.id == portId) return &p;
    return nullptr;
}

const EthernetPortConfig* NetworkConfig::FindEther(const std::string& portId) const
{
    for (const auto& p : ethernet)
        if (p.id == portId) return &p;
    return nullptr;
}

bool NetworkConfig::ResolveDevice(const NetworkDevice& dev, ResolvedDevice& out,
                                 std::string* err) const
{
    if (dev.port.empty()) {
        if (err != nullptr) *err = "设备未填端口（COM0/COM1/ETH_A/ETH_B）";
        return false;
    }
    const SerialPortConfig* sp = FindSerial(dev.port);
    const EthernetPortConfig* ep = sp == nullptr ? FindEther(dev.port) : nullptr;
    if (sp == nullptr && ep == nullptr) {
        if (err != nullptr)
            *err = "端口 '" + dev.port + "' 不存在（现有串口/网口 id 见 network 段）";
        return false;
    }
    const bool serial = sp != nullptr;
    // 介质与协议必须对得上：串口上的 modbus_tcp_* 是写岔了，宁可在装载期报错
    if (serial && !IsSerialProtocol(dev.protocol)) {
        if (err != nullptr) *err = "协议 '" + dev.protocol + "' 不能配在串口上";
        return false;
    }
    if (!serial && !IsEthernetProtocol(dev.protocol)) {
        if (err != nullptr) *err = "协议 '" + dev.protocol + "' 不能配在网口上";
        return false;
    }
    if (dev.inCount < 0 || dev.outCount < 0 || dev.inByte < 0 || dev.outByte < 0 ||
        dev.inByte + dev.inCount > IoConfig::kBytesMax ||
        dev.outByte + dev.outCount > IoConfig::kBytesMax) {
        if (err != nullptr)
            *err = "映像字节段非法（负值或超过 " +
                   std::to_string(IoConfig::kBytesMax) + " 字节上限）";
        return false;
    }
    if (dev.unit < 0 || dev.unit > 247) {
        if (err != nullptr) *err = "单元号/站号必须在 0..247";
        return false;
    }
    if (dev.tcpPort < 0 || dev.tcpPort > 65535) {
        if (err != nullptr) *err = "端口号必须在 0..65535";
        return false;
    }

    out = ResolvedDevice{};
    out.portId = dev.port;
    out.protocol = dev.protocol;
    out.name = dev.name;
    out.serial = serial;
    if (serial) {
        out.type = sp->type;
        out.baud = sp->baud;
        out.parity = sp->parity;
        out.dataBits = sp->dataBits;
        out.stopBits = sp->stopBits;
        out.responseTimeoutMs = sp->responseTimeoutMs;
        out.interFrameDelayMs = sp->interFrameDelayMs;
        out.unit = dev.unit > 0 ? dev.unit : sp->unitId;
    } else {
        out.host = !dev.host.empty() ? dev.host : ep->peerIp;
        out.tcpPort = dev.tcpPort > 0 ? dev.tcpPort : ep->tcpPort;
        out.unit = dev.unit > 0 ? dev.unit : ep->unitId;
        out.timeoutMs = ep->timeoutMs;
    }
    out.inByte = dev.inByte;
    out.inCount = dev.inCount;
    out.outByte = dev.outByte;
    out.outCount = dev.outCount;
    out.pollMs = dev.pollMs < 0 ? 0 : dev.pollMs;
    out.addr = dev.addr < 0 ? 0 : dev.addr;
    out.aux = dev.aux < 0 ? 0 : dev.aux;
    return true;
}

bool NetworkConfig::IsSerialProtocol(const std::string& p)
{
    return p == "modbus_master" || p == "modbus_slave" || p == "free";
}

bool NetworkConfig::IsEthernetProtocol(const std::string& p)
{
    return p == "modbus_tcp_master" || p == "modbus_tcp_slave" ||
           p == "melsec_master" || p == "enip_scanner" || p == "enip_adapter";
}

const char* NetworkConfig::SerialProtocolText()
{
    return "modbus_master / modbus_slave / free";
}

const char* NetworkConfig::EthernetProtocolText()
{
    return "modbus_tcp_master / modbus_tcp_slave / melsec_master / "
           "enip_scanner / enip_adapter";
}

std::vector<std::string> ProjectDoc::ProgramOrder() const {
    std::vector<std::string> order;
    auto pushUnique = [&](const std::string& name) {
        if (name.empty()) return;
        if (std::find(order.begin(), order.end(), name) != order.end()) return;
        const PouDoc* p = FindPou(name);
        if (p == nullptr || p->kind != PouKind::Program) return;
        order.push_back(name);
    };
    if (!tasks.empty()) {
        for (const auto& t : tasks)
            for (const auto& n : t.pous) pushUnique(n);
        // 未排入任务的 PROGRAM 追加在后（保证仍被执行）
        for (const auto& p : pous)
            if (p.kind == PouKind::Program) pushUnique(p.name);
    } else {
        for (const auto& p : pous)
            if (p.kind == PouKind::Program) order.push_back(p.name);
    }
    return order;
}

const PouDoc* ProjectDoc::FindPou(const std::string& name) const {
    for (const auto& p : pous)
        if (p.name == name) return &p;
    return nullptr;
}

PouDoc* ProjectDoc::FindPou(const std::string& name) {
    for (auto& p : pous)
        if (p.name == name) return &p;
    return nullptr;
}

std::vector<std::string> AxisStatusVars(const std::string& axisName) {
    return {
        axisName + "_ACT_POS", axisName + "_ACT_SPD", axisName + "_BUSY",
        axisName + "_DONE",    axisName + "_ERR",     axisName + "_HOMED",
    };
}

std::vector<std::pair<std::string, std::string>> VisibleVarDecls(const ProjectDoc& doc) {
    std::vector<std::pair<std::string, std::string>> out;
    std::set<std::string> seen;   // 重名先到先得：与运行时"先登记者为准"同口径
    auto add = [&](const std::string& n, const std::string& t) {
        if (n.empty() || !seen.insert(n).second) return;
        out.emplace_back(n, t);
    };
    for (const auto& g : doc.globals) add(g.name, g.type);
    for (const auto& p : doc.pous) {
        for (const auto& v : p.vars) add(v.name, v.type);
        if (p.language == PouLanguage::Ld)
            for (const auto& s : p.ir.symbols) add(s.name, s.type);
    }
    for (const auto& b : doc.ethercat.ioBits) {
        // 类型随位宽而定：位通道是 BOOL，多字节通道按位宽给 BYTE/WORD/DWORD
        // （ESI 导进来的 AI/AO、状态字等就靠这个拿到正确类型，否则会被当 BOOL 用）。
        const char* t = "BOOL";
        if (b.bits > 1 && b.bits <= 8)       t = "BYTE";
        else if (b.bits > 8 && b.bits <= 16) t = "WORD";
        else if (b.bits > 16)                t = "DWORD";
        add(b.name, t);
    }
    for (const auto& a : doc.ethercat.axes) {
        add(a.name, "AXIS_REF");  // MC_* 轴引用实例（.Id/.bSim 成员由内置 TYPE 提供）
        const auto names = AxisStatusVars(a.name);
        for (size_t i = 0; i < names.size(); ++i)
            add(names[i], i < 2 ? "DINT" : "BOOL");   // 0/1=位置/速度，2..5=状态位
    }
    for (const auto& g : doc.ethercat.groups)
        add(g.name, "AXIS_GROUP_REF");  // MC_* 轴组引用实例
    return out;
}

bool IsVarExported(const ProjectDoc& doc, const std::string& name) {
    // 声明属性 none = 不发布（CODESYS 的 {attribute 'symbol' := 'none'}：
    // 即使符号配置里勾着也不导出）。放在 exclude 之前：属性是声明的硬口径。
    if (SymbolAttributeAccessOf(doc, name) == SymbolAccess::None) return false;
    if (doc.symbols.exclude.empty()) return true;   // 没配过 = 全导出（历史行为）
    const std::string low = LowerAscii(TrimAscii(name));
    for (const auto& e : doc.symbols.exclude)
        if (LowerAscii(TrimAscii(e)) == low) return false;
    return true;
}

bool IsStringIecType(const std::string& type) {
    std::string up;
    up.reserve(type.size());
    for (char c : type)
        up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (up.empty()) return false;
    auto starts = [&up](const char* p) { return up.rfind(p, 0) == 0; };
    // LSTRING is a string family too -- the old ShapeOfType check only knew
    // STRING/WSTRING, which mapped LSTRING slots to Int32 nodes.
    return starts("STRING") || starts("WSTRING") || starts("LSTRING") ||
           starts("CHAR") || starts("WCHAR");
}

namespace {
// 名字是否在名单里（大小写不敏感，与 exclude 同一口径）
bool NamesContain(const std::vector<std::string>& v, const std::string& lowName) {
    for (const auto& e : v)
        if (LowerAscii(TrimAscii(e)) == lowName) return true;
    return false;
}

// 根名 = 第一个 '.'（结构体成员）或 '['（数组元素）之前的部分。
std::string SymbolRootName(const std::string& low) {
    const size_t cut = low.find_first_of(".[");
    return (cut != std::string::npos && cut > 0) ? low.substr(0, cut) : low;
}

// 声明级属性的取值：CODESYS {attribute 'symbol' := 'none'|'read'|'write'|'readwrite'}。
// attrs 的存储形态有两种（编辑器的声明表存成 "symbol' := 'read"，手写 JSON 可能带
// 完整花括号），这里按 token 解析，不依赖外层形状；{attribute 'symbol'} 无值按官方
// 口径缺省 readwrite。
SymbolAccess ParseSymbolAttribute(const std::string& attrs) {
    const std::string low = LowerAscii(attrs);
    auto boundary = [&low](size_t p, size_t n) {
        const bool before = p == 0 || !(std::isalnum(static_cast<unsigned char>(low[p - 1])) ||
                                       low[p - 1] == '_');
        const bool after = p + n >= low.size() ||
                           !(std::isalnum(static_cast<unsigned char>(low[p + n])) ||
                             low[p + n] == '_');
        return before && after;
    };
    // 后出现者覆盖：段级 pragma 由 StDecl 拼在变量行 pragma 之前，变量行同名
    // pragma 必须是最终值（CODESYS：行内设置覆盖声明编辑器首行的整段默认）。
    SymbolAccess found = SymbolAccess::Auto;
    size_t pos = 0;
    while ((pos = low.find("symbol", pos)) != std::string::npos) {
        if (!boundary(pos, 6)) {
            pos += 6;
            continue;
        }
        const size_t comma = low.find(',', pos + 6);
        const std::string seg =
            low.substr(pos + 6, comma == std::string::npos ? std::string::npos
                                                           : comma - pos - 6);
        auto token = [&seg](const char* w) {
            size_t p = 0;
            while ((p = seg.find(w, p)) != std::string::npos) {
                const bool before = p == 0 || !(std::isalnum(static_cast<unsigned char>(seg[p - 1])) ||
                                                seg[p - 1] == '_');
                const size_t e = p + std::strlen(w);
                const bool after = e >= seg.size() ||
                                   !(std::isalnum(static_cast<unsigned char>(seg[e])) ||
                                     seg[e] == '_');
                if (before && after) return true;
                p = e;
            }
            return false;
        };
        if (token("readwrite")) found = SymbolAccess::ReadWrite;
        else if (token("write")) found = SymbolAccess::WriteOnly;
        else if (token("read")) found = SymbolAccess::ReadOnly;
        else if (token("none")) found = SymbolAccess::None;
        else found = SymbolAccess::ReadWrite;   // {attribute 'symbol'}：官方缺省
        pos += 6;
    }
    return found;
}

int AccessBits(SymbolAccess a) {
    switch (a) {
    case SymbolAccess::ReadOnly:  return 1;
    case SymbolAccess::ReadWrite: return 3;
    case SymbolAccess::WriteOnly: return 2;
    case SymbolAccess::None:      return 0;
    case SymbolAccess::Auto:      return 3;
    }
    return 3;
}

SymbolAccess BitsToAccess(int bits) {
    switch (bits) {
    case 0: return SymbolAccess::None;
    case 1: return SymbolAccess::ReadOnly;
    case 2: return SymbolAccess::WriteOnly;
    default: return SymbolAccess::ReadWrite;
    }
}
}  // namespace

SymbolAccess SymbolAccessFromAttrs(const std::string& attrs)
{
    return ParseSymbolAttribute(attrs);
}

const VarDecl* FindSymbolDecl(const ProjectDoc& doc, const std::string& name) {
    const std::string low = LowerAscii(TrimAscii(name));
    if (low.empty()) return nullptr;
    auto hit = [&low](const std::string& n) { return LowerAscii(n) == low; };
    for (const auto& g : doc.globals)
        if (hit(g.name)) return &g;
    for (const auto& p : doc.pous)
        for (const auto& v : p.vars)
            if (hit(v.name)) return &v;
    return nullptr;
}

SymbolAccess SymbolAttributeAccessOf(const ProjectDoc& doc, const std::string& name) {
    const std::string low = LowerAscii(TrimAscii(name));
    if (low.empty()) return SymbolAccess::Auto;
    if (const VarDecl* v = FindSymbolDecl(doc, low)) {
        const SymbolAccess a = ParseSymbolAttribute(v->attrs);
        if (a != SymbolAccess::Auto) return a;
    }
    const std::string root = SymbolRootName(low);
    if (root != low) {
        if (const VarDecl* v = FindSymbolDecl(doc, root))
            return ParseSymbolAttribute(v->attrs);
    }
    return SymbolAccess::Auto;
}

std::string SymbolCommentOf(const ProjectDoc& doc, const std::string& name,
                            const std::string& typeComment) {
    // 成员注释比根声明更具体：结构体成员写了自己的说明，就没理由再显示整块的说明。
    const std::string member = TrimAscii(typeComment);
    if (!member.empty()) return member;
    const std::string low = LowerAscii(TrimAscii(name));
    if (low.empty()) return std::string();
    if (const VarDecl* v = FindSymbolDecl(doc, low)) return v->comment;
    const std::string root = SymbolRootName(low);
    if (root != low) {
        if (const VarDecl* v = FindSymbolDecl(doc, root)) return v->comment;
    }
    return std::string();
}

namespace {
// 名单请求：先精确名、再根名；同一层内 readOnly → readWrite → writeOnly
// （同名跨名单在装载期已被 ValidateSymbolConfig 拒绝）。
SymbolAccess ListAccessOf(const ProjectDoc& doc, const std::string& low) {
    auto pick = [&](const std::string& n) -> SymbolAccess {
        if (NamesContain(doc.symbols.readOnly, n)) return SymbolAccess::ReadOnly;
        if (NamesContain(doc.symbols.readWrite, n)) return SymbolAccess::ReadWrite;
        if (NamesContain(doc.symbols.writeOnly, n)) return SymbolAccess::WriteOnly;
        return SymbolAccess::Auto;
    };
    const SymbolAccess exact = pick(low);
    if (exact != SymbolAccess::Auto) return exact;
    const std::string root = SymbolRootName(low);
    return root == low ? SymbolAccess::Auto : pick(root);
}
}  // namespace

SymbolAccess SymbolAccessOf(const ProjectDoc& doc, const std::string& name,
                            const std::string& typeAttrs) {
    const std::string low = LowerAscii(TrimAscii(name));
    if (low.empty()) return SymbolAccess::Auto;
    // 根声明属性先判：none = 整个变量不发布，成员级属性也不能把它救回来。
    // 其余情况下成员级属性更具体，覆盖根声明；没写成员属性才用根声明。
    SymbolAccess max = SymbolAttributeAccessOf(doc, low);
    const SymbolAccess member = SymbolAccessFromAttrs(typeAttrs);
    if (max != SymbolAccess::None && member != SymbolAccess::Auto) max = member;
    const SymbolAccess req = ListAccessOf(doc, low);
    if (max == SymbolAccess::Auto) return req;
    if (req == SymbolAccess::Auto) return max;
    // 属性是上限（CODESYS 的 Maximal）：名单只能在上限内收窄；要求越界时
    // 取上限，而不是把符号变成"两个都不是"的怪状态。
    const int both = AccessBits(req) & AccessBits(max);
    if (both == 0) return max;
    return BitsToAccess(both);
}

SymbolRights SymbolRightsOf(const ProjectDoc& doc, const std::string& name,
                            const std::string& type, const std::string& typeAttrs) {
    SymbolRights r;
    switch (SymbolAccessOf(doc, name, typeAttrs)) {
    case SymbolAccess::ReadOnly:  r.readable = true;  r.writable = false; break;
    case SymbolAccess::ReadWrite: r.readable = true;  r.writable = true;  break;
    case SymbolAccess::WriteOnly: r.readable = false; r.writable = true;  break;
    case SymbolAccess::None:      r.readable = false; r.writable = false; break;
    case SymbolAccess::Auto:
        // 按类型：字符串族只读（写回调按声明容量截断，能力是有的；默认收紧是历史行为，
        // 想开放就在符号配置里点名 readWrite 或加 {attribute 'symbol' := 'readwrite'}）。
        // 读权限与类型无关：Auto 恒可读。
        r.readable = true;
        r.writable = !IsStringIecType(type);
        break;
    }
    return r;
}

bool IsSymbolWritable(const ProjectDoc& doc, const std::string& name,
                      const std::string& type) {
    return SymbolRightsOf(doc, name, type).writable;
}

bool IsSymbolReadable(const ProjectDoc& doc, const std::string& name,
                      const std::string& type) {
    return SymbolRightsOf(doc, name, type).readable;
}

bool ValidateSymbolConfig(const SymbolExportConfig& cfg, std::string* err) {
    struct List {
        const std::vector<std::string>* v;
        const char* name;
    };
    const List lists[] = {{&cfg.readOnly, "readOnly"},
                          {&cfg.readWrite, "readWrite"},
                          {&cfg.writeOnly, "writeOnly"}};
    for (int i = 0; i < 3; ++i)
        for (int j = i + 1; j < 3; ++j)
            for (const auto& a : *lists[i].v)
                for (const auto& b : *lists[j].v)
                    if (LowerAscii(TrimAscii(a)) == LowerAscii(TrimAscii(b))) {
                        if (err != nullptr)
                            *err = std::string("ldproj.symbols: 「") + a + "」同时出现在 " +
                                   lists[i].name + " 与 " + lists[j].name +
                                   " 里（同一符号不能同时设两种访问权）";
                        return false;
                    }
    return true;
}

std::vector<std::pair<std::string, std::string>> ExportedVarDecls(const ProjectDoc& doc) {
    auto out = VisibleVarDecls(doc);
    // 没有快路径：属性 none 不写进 exclude，也必须在这里被滤掉；符号量不大，
    // 每项查一次声明属性可以接受（顺序见下）。
    // 顺序保持 VisibleVarDecls 原序（erase-remove）：上位机与地址表按它逐条对齐，
    // 这里一排序，"第 N 个符号"的含义就变了。
    out.erase(std::remove_if(out.begin(), out.end(),
                             [&doc](const std::pair<std::string, std::string>& vd) {
                                 return !IsVarExported(doc, vd.first);
                             }),
              out.end());
    return out;
}

// ---- 记忆区划分的成员实现 ----
// 定义在 ladderapp 命名空间之内（与 ProjectDoc.hpp 的声明匹配）。
// 不能留在文件头的匿名命名空间里：那是内部链接，会与外部声明冲突。
const char* MemoryConfig::AreaName(Area a) {
    switch (a) {
        case Program: return "程序";
        case Data:    return "数据";
        case Retain:  return "掉电保持";
        case Mem:     return "%M 区";
        case Input:   return "%I 区";
        case Output:  return "%Q 区";
        default:      return "?";
    }
}

long long MemoryConfig::Bytes(Area a) const {
    switch (a) {
        case Program: return programBytes;
        case Data:    return dataBytes;
        case Retain:  return retainBytes;
        case Mem:     return memBytes;
        case Input:   return inputBytes;
        case Output:  return outputBytes;
        default:      return 0;
    }
}

long long& MemoryConfig::Mutable(Area a) {
    switch (a) {
        case Program: return programBytes;
        case Data:    return dataBytes;
        case Retain:  return retainBytes;
        case Mem:     return memBytes;
        case Input:   return inputBytes;
        case Output:  return outputBytes;
        default:      return programBytes;   // 非法 a 自负，返回可写但不会被读的槽
    }
}

nlohmann::json MemUsageReport::ToJson() const {
    nlohmann::json j;
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& a : areas) {
        arr.push_back({{"area", a.area},
                       {"name", MemoryConfig::AreaName(static_cast<MemoryConfig::Area>(a.area))},
                       {"total", a.totalBytes},
                       {"used", a.usedBytes},
                       {"free", a.freeBytes},
                       {"percent", a.percent}});
    }
    j["areas"] = std::move(arr);
    nlohmann::json al = nlohmann::json::array();
    for (const auto& m : allocations) {
        al.push_back({{"address", m.address},
                      {"pou", m.pou},
                      {"var", m.var},
                      {"type", m.type},
                      {"firstByte", m.firstByte},
                      {"lastByte", m.lastByte},
                      {"status", m.status}});
    }
    j["allocations"] = std::move(al);
    j["overflow"] = overflow;
    return j;
}

} // namespace ladderapp
