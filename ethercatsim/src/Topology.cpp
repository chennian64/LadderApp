// 拓扑装配实现：极简 key=value 行解析（不引第三方，够用就好）。
#include "ladderapp/ethercatsim/Topology.hpp"

#include <cctype>
#include <cstdlib>
#include <sstream>

namespace ladderapp {
namespace ecsim {

namespace {

std::vector<std::string> SplitWhitespace(const std::string& line) {
    std::vector<std::string> out;
    std::istringstream is(line);
    std::string tok;
    while (is >> tok) out.push_back(tok);
    return out;
}

bool ParseU32Hex(const std::string& s, std::uint32_t& v) {
    try {
        v = static_cast<std::uint32_t>(std::stoul(s, nullptr, 0));
        return true;
    } catch (...) {
        return false;
    }
}

}  // namespace

std::string DefaultTopologyText() {
    return "# 缺省拓扑：一台虚拟伺服 + 一个 16DI/16DO 端子\n"
           "motor name=Axis1 product=0x000C0112\n"
           "io    name=IO1   slots=0x620\n";
}

bool BuildRing(const std::string& text, SimRing& ring,
               std::vector<std::unique_ptr<VirtualSlave>>& owners, std::string& err) {
    ring.Clear();
    owners.clear();
    std::istringstream in(text);
    std::string line;
    int lineNo = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        const std::size_t hash = line.find('#');
        if (hash != std::string::npos) line = line.substr(0, hash);
        const auto toks = SplitWhitespace(line);
        if (toks.empty()) continue;
        const std::string kind = toks[0];
        std::string name;
        std::vector<std::string> slots;
        std::uint32_t vendor = 0, product = 0;
        bool hasVendor = false, hasProduct = false;
        for (std::size_t i = 1; i < toks.size(); ++i) {
            const std::size_t eq = toks[i].find('=');
            if (eq == std::string::npos) {
                err = "第 " + std::to_string(lineNo) + " 行无法解析的项: " + toks[i];
                return false;
            }
            const std::string key = toks[i].substr(0, eq);
            const std::string val = toks[i].substr(eq + 1);
            if (key == "name") {
                name = val;
            } else if (key == "vendor") {
                if (!ParseU32Hex(val, vendor)) { err = "vendor 不是整数: " + val; return false; }
                hasVendor = true;
            } else if (key == "product") {
                if (!ParseU32Hex(val, product)) { err = "product 不是整数: " + val; return false; }
                hasProduct = true;
            } else if (key == "slots") {
                std::string cur;
                std::istringstream ss(val);
                while (std::getline(ss, cur, ',')) {
                    if (!cur.empty()) slots.push_back(cur);
                }
            } else {
                err = "第 " + std::to_string(lineNo) + " 行未知键: " + key;
                return false;
            }
        }
        if (kind == "motor") {
            auto d = std::make_unique<VirtualDrive>();
            VirtualDrive::DriveConfig c;
            if (hasVendor) c.vendorId = vendor;
            if (hasProduct) c.productCode = product;
            if (!name.empty()) c.name = name;
            if (!d->Init(c)) { err = "第 " + std::to_string(lineNo) + " 行：马达初始化失败"; return false; }
            ring.Add(d.get());
            owners.push_back(std::move(d));
        } else if (kind == "io") {
            auto io = std::make_unique<VirtualIo>();
            VirtualIo::IoConfig c;
            if (hasVendor) c.vendorId = vendor;
            if (hasProduct) c.productCode = product;
            if (!name.empty()) c.name = name;
            c.slots.clear();
            for (const auto& s : slots) {
                std::uint32_t v = 0;
                if (!ParseU32Hex(s, v)) { err = "slots 里有非整数: " + s; return false; }
                c.slots.push_back(v);
            }
            if (c.slots.empty()) c.slots.push_back(VirtualIo::kSlot1616A);
            if (!io->Init(c)) { err = "第 " + std::to_string(lineNo) + " 行：IO 初始化失败"; return false; }
            ring.Add(io.get());
            owners.push_back(std::move(io));
        } else {
            err = "第 " + std::to_string(lineNo) + " 行未知设备类型: " + kind;
            return false;
        }
    }
    if (ring.SlaveCount() == 0) {
        err = "拓扑里没有从站（至少写一行 motor 或 io）";
        return false;
    }
    return true;
}

}  // namespace ecsim
}  // namespace ladderapp
