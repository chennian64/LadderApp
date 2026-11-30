// Modbus 地址映射表实现：四类地址区各自从 0 起编，地址只依赖工程组态与
// 变量声明（不依赖运行值），构建一次后上位机即可固化使用。
#include "ModbusMap.h"

#include <cstring>

#include "RuntimeEngine.h"

namespace ladderapp {
namespace rt {

namespace {

// 声明类型 -> 数据形态（类型名已由 RuntimeEngine 归一为大写规范名）
// 'b'=位（进线圈/离散区） 'r'=浮点（IEEE754 单精度 2 寄存器）
// 's'=字符串（Modbus 无对应形态，不映射） 'i'=整型（32 位补码 2 寄存器）
char ShapeOfType(const std::string& t) {
    if (t.empty()) return 'i';                      // 未登记类型按整型兜底
    if (t == "BOOL") return 'b';
    if (t == "REAL" || t == "LREAL") return 'r';
    if (t.compare(0, 6, "STRING") == 0 || t.compare(0, 7, "WSTRING") == 0 ||
        t == "CHAR" || t == "WCHAR")
        return 's';
    return 'i';  // BYTE/WORD/DINT/TIME/枚举别名等一律按整型承载
}

void PushEntry(std::vector<ModbusMapEntry>& region, int addr, int count,
               const std::string& name, const std::string& type, bool ro) {
    ModbusMapEntry e;
    e.addr = addr;
    e.count = count;
    e.name = name;
    e.type = type;
    e.readOnly = ro;
    region.push_back(e);
}

}  // namespace

int ModbusMap::CoilOf(const std::string& name) const {
    for (const auto& e : coils)
        if (e.name == name) return e.addr;
    return -1;
}

int ModbusMap::HoldingOf(const std::string& name) const {
    for (const auto& e : holding)
        if (e.name == name) return e.addr;
    return -1;
}

nlohmann::json ModbusMap::ToJson() const {
    auto region = [](const std::vector<ModbusMapEntry>& es) {
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& e : es) {
            arr.push_back({{"addr", e.addr},
                           {"count", e.count},
                           {"name", e.name},
                           {"type", e.type},
                           {"ro", e.readOnly}});
        }
        return arr;
    };
    nlohmann::json j;
    j["coils"] = region(coils);
    j["inputs"] = region(inputs);
    j["holding"] = region(holding);
    j["inputRegs"] = region(inputRegs);
    return j;
}

ModbusMap BuildModbusMap(RuntimeEngine& engine) {
    ModbusMap map;
    if (!engine.Loaded()) return map;  // 未装载工程没有可映射的对象

    // 取带锁快照，避免在线更改在 varsMtx_ 内整体换表时与 Modbus/Device 服务线程并发竞争（N11）
    const ProjectDoc doc = engine.ProjectSnapshot();
    const auto types = engine.VarTypesSnapshot();

    // 不进可写区的名字：输入位（只读反馈）、轴状态变量（只读反馈）
    std::map<std::string, bool> feedbackOnly;
    for (const auto& b : doc.ethercat.ioBits)
        if (b.input) feedbackOnly[b.name] = true;
    for (const auto& a : doc.ethercat.axes)
        for (const auto& n : AxisStatusVars(a.name)) feedbackOnly[n] = true;

    // ---- 离散输入区（02，只读位）：**位**输入按配置序，随后每轴状态位 ----
    // 位宽 >1 的输入通道是 WORD/DWORD 之类的数值反馈，进不了 1 位的离散输入区，
    // 归到下面的输入寄存器区（04）去，否则 Modbus 客户端读到的只是它的最低位。
    int addr = 0;
    for (const auto& b : doc.ethercat.ioBits)
        if (b.input && b.bits <= 1)
            PushEntry(map.inputs, addr++, 1, b.name, "BOOL", true);
    for (const auto& a : doc.ethercat.axes) {
        const auto names = AxisStatusVars(a.name);
        // names: 0=_ACT_POS 1=_ACT_SPD（数值，见输入寄存器区），2..5 四个状态位
        for (size_t i = 2; i < names.size(); ++i)
            PushEntry(map.inputs, addr++, 1, names[i], "BOOL", true);
    }

    // ---- 线圈区（01/05/15，可写位）与保持寄存器区（03/06/16，可写数值）----
    // types 是 std::map，天然按变量名排序 -> 地址分配稳定
    int coilAddr = 0;
    int holdAddr = 0;
    for (const auto& [name, type] : types) {
        if (feedbackOnly.count(name) != 0) continue;
        const char shape = ShapeOfType(type);
        if (shape == 's') continue;  // 字符串不进 Modbus
        if (shape == 'b') {
            PushEntry(map.coils, coilAddr++, 1, name, type, false);
        } else {
            PushEntry(map.holding, holdAddr, kHoldingRegsPerVar, name, type, false);
            holdAddr += kHoldingRegsPerVar;
        }
    }

    // ---- 输入寄存器区（04，只读）：固定状态块 0..7 + 每轴反馈 ----
    addr = 0;
    PushEntry(map.inputRegs, addr, 1, "state", "0=stop,1=run,2=pause", true);
    addr += 1;
    PushEntry(map.inputRegs, addr, 1, "loaded", "0/1", true);
    addr += 1;
    PushEntry(map.inputRegs, addr, 2, "cycleUs", "u32 低字在前", true);
    addr += 2;
    PushEntry(map.inputRegs, addr, 1, "programCount", "u16", true);
    addr += 1;
    PushEntry(map.inputRegs, addr, 2, "uptimeSec", "u32 低字在前", true);
    addr += 2;
    PushEntry(map.inputRegs, addr, 1, "reserved", "0", true);
    addr += 1;  // -> 8
    for (const auto& a : doc.ethercat.axes) {
        const auto names = AxisStatusVars(a.name);
        if (names.size() >= 2) {
            PushEntry(map.inputRegs, addr, 2, names[0], "DINT 低字在前", true);
            addr += 2;
            PushEntry(map.inputRegs, addr, 2, names[1], "DINT 低字在前", true);
            addr += 2;
        }
    }
    // 位宽 >1 的输入通道（模拟量、状态字）：按位宽给 1..2 个寄存器，低字在前。
    // 放在固定块与轴反馈之后，地址按配置序稳定。
    for (const auto& b : doc.ethercat.ioBits) {
        if (!b.input || b.bits <= 1) continue;
        const int nRegs = b.bits <= 16 ? 1 : 2;
        const std::string desc = b.bits <= 8    ? "BYTE"
                                 : b.bits <= 16 ? "WORD"
                                                : "DWORD 低字在前";
        PushEntry(map.inputRegs, addr, nRegs, b.name, desc, true);
        addr += nRegs;
    }
    return map;
}

void ValueToRegs(const IrValue& value, bool real, std::uint16_t out[2]) {
    std::uint32_t bits = 0;
    if (real) {
        const float f = static_cast<float>(value.AsReal());
        std::memcpy(&bits, &f, sizeof(bits));
    } else {
        bits = static_cast<std::uint32_t>(static_cast<std::int32_t>(value.AsInt()));
    }
    out[0] = static_cast<std::uint16_t>(bits & 0xFFFFu);
    out[1] = static_cast<std::uint16_t>((bits >> 16) & 0xFFFFu);
}

IrValue RegsToValue(const std::uint16_t in[2], bool real) {
    const std::uint32_t bits = static_cast<std::uint32_t>(in[0]) |
                               (static_cast<std::uint32_t>(in[1]) << 16);
    if (real) {
        float f = 0.0f;
        std::memcpy(&f, &bits, sizeof(f));
        return IrValue::FromReal(static_cast<double>(f));
    }
    return IrValue(static_cast<long long>(static_cast<std::int32_t>(bits)));
}

}  // namespace rt
}  // namespace ladderapp
