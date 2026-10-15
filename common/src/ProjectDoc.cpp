#include "ladderapp/common/ProjectDoc.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <set>
#include <sstream>

namespace ladderapp {

namespace {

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
        if (!ReadInt(e, "watchdogUs", 0, t.watchdogUs, p, err)) return false;
        // single 缺省 false（旧工程没有这项）；真值只能是 true
        if (e.contains("single") && !e.at("single").is_boolean()) {
            err = p + ".single: must be bool"; return false;
        }
        t.single = e.value("single", false);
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
    // 展平名占用表：先放全部顶层 POU 名，成员展平名撞它们就是冲突
    std::set<std::string> usedFlats;
    for (const auto& p : doc.pous) usedFlats.insert(p.name);

    for (const auto& ownerPou : doc.pous) {
        // FUNCTION 不可携带子对象（UI 也不给入口）；INTERFACE 只有方法签名，
        // 更不可能挂动作/属性/转移 —— 它的"方法"就是接口方法本身（写在源文本里）。
        if (ownerPou.kind == PouKind::Function || ownerPou.kind == PouKind::Interface)
            continue;
        const bool isPrg = ownerPou.kind == PouKind::Program;

        std::set<std::string> memberSeen;
        for (const auto& m : ownerPou.members) {
            if (!memberSeen.insert(m.name).second)
                out.errors.push_back("POU '" + ownerPou.name + "' 的成员名 '" +
                                     m.name + "' 重复");

            // 构造一条合成条目并登记展平名；冲突仍保留条目（便于诊断定位），
            // 但错误必须点名。
            const auto make = [&](const std::string& flat,
                                  const std::string& accessor,
                                  PouLanguage lang,
                                  const std::string& retType,
                                  bool declOnly) {
                if (!usedFlats.insert(flat).second)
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
    // 只处理整数初值（图形宿主的变量表初值）：实型/字符串声明初值在 ST 文本里
    // 才有，那种宿主不会走本路径
    std::vector<const VarDecl*> inits;
    for (const auto& v : ownerVars)
        if ((v.init != 0 || !v.initText.empty()) && !v.name.empty())
            inits.push_back(&v);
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
        IrOp s;
        s.op = ir::OP_SET_VAR_TO_LITERAL;
        s.name1 = "__self_" + v->name;
        s.literal = IrValue(v->init);
        block.push_back(s);
    }
    IrOp done;
    done.op = 1;   // SET_BIT
    done.name1 = flag;
    block.push_back(done);
    IrOp end;
    end.op = 61;   // END_IF（与守卫 51 配对）
    block.push_back(end);

    body.insert(body.begin(), block.begin(), block.end());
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

nlohmann::json ProjectDoc::ToJson() const {
    nlohmann::json j;
    j["format"] = 4;  // v4：ethercat 增轴缩放/轴组/凸轮表（旧版缺字段按缺省读）
    // 顶层 ladder/ir = 首个 LD POU 的镜像（旧版运行时/工具兼容；新版按 POU 读取）
    const PouDoc* firstLd = nullptr;
    for (const auto& p : pous)
        if (p.language == PouLanguage::Ld) { firstLd = &p; break; }
    j["ladder"] = firstLd != nullptr ? firstLd->ladder : nlohmann::json::object();
    nlohmann::json pousArr = nlohmann::json::array();
    for (const auto& p : pous) pousArr.push_back(PouToJson(p));
    j["pous"] = std::move(pousArr);
    // POU 分组台账（可选；空 = 没有文件加，老工具读到没有这个键照常工作）。
    // 只写台账里有的路径，不把"每个 POU 的 group 前缀"再展开一遍 —— 读侧会补。
    if (!pouFolders.empty()) j["pouFolders"] = pouFolders;
    nlohmann::json globalsArr = nlohmann::json::array();
    for (const auto& v : globals) globalsArr.push_back(VarDeclToJson(v));
    j["globals"] = std::move(globalsArr);
    nlohmann::json tasksArr = nlohmann::json::array();
    for (const auto& t : tasks) {
        nlohmann::json tj = {{"name", t.name}, {"intervalUs", t.intervalUs},
                             {"priority", t.priority}, {"watchdogUs", t.watchdogUs}};
        if (t.single) tj["single"] = true;   // 缺省 false 不落盘，旧读侧零改动
        tj["pous"] = t.pous;
        tasksArr.push_back(std::move(tj));
    }
    j["tasks"] = std::move(tasksArr);
    if (!stTypes.empty()) j["stTypes"] = stTypes;
    if (!configText.empty()) j["config"] = configText;
    // 库台账（可选；空 = 工程没引用库，老工具读不到这个键照常工作）
    if (!libraries.empty()) {
        nlohmann::json libArr = nlohmann::json::array();
        for (const auto& l : libraries) {
            nlohmann::json lj;
            lj["name"] = l.name;
            if (!l.version.empty())  lj["version"] = l.version;
            if (!l.vendor.empty())   lj["vendor"] = l.vendor;
            if (!l.file.empty())     lj["file"] = l.file;
            if (!l.pous.empty())     lj["pous"] = l.pous;
            if (!l.types.empty())    lj["types"] = l.types;
            if (!l.globals.empty())  lj["globals"] = l.globals;
            libArr.push_back(std::move(lj));
        }
        j["libraries"] = std::move(libArr);
    }
    j["ir"] = IrToJson(firstLd != nullptr ? firstLd->ir : IrProgram{});
    j["ethercat"] = EtherCatToJson(ethercat);
    j["io"] = IoToJson(io);
    j["network"] = NetworkToJson(network);   // 网络组态（端口矩阵 + 服务端口）
    j["memory"] = MemoryToJson(memory);       // 记忆区划分（各区容量上限）
    // 微分监视器登记（可选；空数组不写，老工程/回归夹具的字节保持不变）
    if (!edgeMonitor.empty()) {
        nlohmann::json emArr = nlohmann::json::array();
        for (const auto& e : edgeMonitor) {
            nlohmann::json ej;
            ej["name"] = e.name;
            if (!e.condition.empty()) ej["condition"] = e.condition;
            if (!e.comment.empty())   ej["comment"] = e.comment;
            emArr.push_back(std::move(ej));
        }
        j["edgeMonitor"] = std::move(emArr);
    }
    // 本地高速IO（可选；全缺省不写，老工程/回归夹具的字节保持不变）
    if (!localHsio.IsDefault()) {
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
        // 频率/占空比整段数组恒写：组态段一次写全，读侧 short-array 补缺省的
        // 规则已经存在，没必要在这里做"逐元素才写非缺省"的精打细算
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
        j["localHsio"] = std::move(lh);
    }
    // 顶层未知键透传（selftest.inputs 等回归夹具段）原样带回；已知键不会被覆盖
    if (extraKeys.is_object()) {
        for (auto it = extraKeys.begin(); it != extraKeys.end(); ++it)
            if (!j.contains(it.key())) j[it.key()] = it.value();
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
    if (out.format != 2 && out.format != 3 && out.format != 4) {
        err = "ldproj.format: must be 2, 3 or 4";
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

    // 未知顶层键原样保留（回归夹具的 selftest.inputs 等透传段）：以前 FromJson
    // 只认已知键、ToJson 只写已知键，工程经编辑器载入->保存一轮就静默蒸发。
    static const char* const kKnownKeys[] = {
        "format", "ladder", "st", "pous", "pouFolders", "globals", "tasks",
        "stTypes", "config", "libraries", "ir", "ethercat", "io", "network",
        "memory", "edgeMonitor", "localHsio",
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
    } catch (const nlohmann::json::parse_error& e) {
        err = std::string("ldproj: json parse error: ") + e.what();
        return false;
    }
    return FromJson(j, out, err);
}

bool ProjectDoc::LoadFromFile(const std::string& path, ProjectDoc& out, std::string& err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { err = "cannot open file: " + path; return false; }
    std::ostringstream ss;
    ss << f.rdbuf();
    return LoadFromString(ss.str(), out, err);
}

bool ProjectDoc::SaveToFile(const std::string& path, std::string& err) const {
    std::string text = SaveToString(&err);
    if (!err.empty()) return false;
    std::ofstream f(path, std::ios::binary);
    if (!f) { err = "cannot open file for writing: " + path; return false; }
    f << text;
    if (!f.good()) { err = "write failed: " + path; return false; }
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
