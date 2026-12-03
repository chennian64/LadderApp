#include "AlarmHistoryStore.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <exception>
#include <filesystem>
#include <fstream>
#include <system_error>

#include "BootProject.h"

namespace ladderapp {
namespace rt {

namespace {

constexpr const char* kFileName = "alarm_history.jsonl";

nlohmann::json EventToJson(const AlarmEvent& e)
{
    nlohmann::json j = nlohmann::json{{"seq", e.seq},
                                      {"uptimeMs", e.uptimeMs},
                                      {"wallClock", e.wallClock},
                                      {"name", e.name},
                                      {"message", e.message},
                                      {"class", e.className},
                                      {"priority", e.priority},
                                      {"event", e.event},
                                      {"value", e.value}};
    // 老文件没有这些键：只有非空才写，历史行的字节对老工程保持不变。
    if (!e.messageId.empty()) j["messageId"] = e.messageId;
    if (!e.group.empty()) j["group"] = e.group;
    // 锁存变量是激活那一刻的快照，重启/压缩重写后必须还在：
    // GetAlarms 的在线事件带它，历史不带就会出现"同一条报警两种形状"。
    if (!e.latchValues.empty() || !e.latchTexts.empty()) {
        nlohmann::json lv = nlohmann::json::object();
        for (const auto& kv : e.latchValues) lv[kv.first] = kv.second;
        for (const auto& kv : e.latchTexts) lv[kv.first] = kv.second;
        j["latchValues"] = std::move(lv);
    }
    return j;
}

// 坏行/缺字段/类型不对都返回 false —— 读取端只跳过这一条，不让整份历史作废。
bool EventFromJson(const nlohmann::json& j, AlarmEvent& e)
{
    if (!j.is_object()) return false;
    const auto str = [&j](const char* key, std::string& out) {
        const auto it = j.find(key);
        if (it == j.end() || !it->is_string()) return false;
        out = it->get<std::string>();
        return true;
    };
    const auto num = [&j](const char* key, double& out) {
        const auto it = j.find(key);
        if (it == j.end() || !it->is_number()) return false;
        out = it->get<double>();
        return true;
    };
    const auto integer = [&j](const char* key, long long& out) {
        const auto it = j.find(key);
        if (it == j.end() || !it->is_number_integer()) return false;
        out = it->get<long long>();
        return true;
    };

    const auto seqIt = j.find("seq");
    if (seqIt == j.end()) return false;
    // 正常写出的 seq 是 JSON 正整数（nlohmann 解析成有符号）。存档里若出现无符号
    // 大数，也接受；负数拒绝。两个分支分开取值，避免 get<> 的类型不匹配抛异常。
    if (seqIt->is_number_unsigned()) {
        e.seq = seqIt->get<std::uint64_t>();
    } else if (seqIt->is_number_integer()) {
        const long long s = seqIt->get<long long>();
        if (s < 0) return false;
        e.seq = static_cast<std::uint64_t>(s);
    } else {
        return false;
    }
    long long uptime = 0;
    if (!integer("uptimeMs", uptime)) return false;
    e.uptimeMs = uptime;
    if (!str("wallClock", e.wallClock)) return false;
    if (!str("name", e.name) || e.name.empty()) return false;
    if (!str("message", e.message)) return false;
    // 文本列表取词键：老记录没有，保持空（Snapshot 会用 message 原样显示）。
    const auto midIt = j.find("messageId");
    if (midIt != j.end()) {
        if (!midIt->is_string()) return false;
        e.messageId = midIt->get<std::string>();
    }
    const auto grpIt = j.find("group");
    if (grpIt != j.end()) {
        if (!grpIt->is_string()) return false;
        e.group = grpIt->get<std::string>();
    }
    // 类名/优先级允许缺省（老文件、手工编辑过的行）：等级列空着比整条历史读不出来好。
    const auto clsIt2 = j.find("class");
    if (clsIt2 != j.end()) {
        if (!clsIt2->is_string()) return false;
        e.className = clsIt2->get<std::string>();
    } else {
        e.className.clear();
    }
    const auto prioIt = j.find("priority");
    e.priority = 100;
    if (prioIt != j.end()) {
        if (!prioIt->is_number_integer()) return false;
        e.priority = prioIt->get<int>();
    }
    if (!str("event", e.event) || e.event.empty()) return false;
    // 锁存值：老行没有这个键（保持空）；形状不对只丢这一行，不整份作废。
    const auto latchIt = j.find("latchValues");
    if (latchIt != j.end() && !latchIt->is_null()) {
        if (!latchIt->is_object()) return false;
        for (auto it = latchIt->begin(); it != latchIt->end(); ++it) {
            if (it.value().is_number()) {
                e.latchValues.emplace_back(it.key(), it.value().get<double>());
            } else if (it.value().is_string()) {
                e.latchTexts.emplace_back(it.key(), it.value().get<std::string>());
            } else {
                return false;
            }
        }
    }
    return num("value", e.value);
}

bool EnsureParentDir(const std::string& path, std::string* err)
{
    const std::filesystem::path p(path);
    if (!p.has_parent_path()) return true;
    return BootProject::EnsureDir(p.parent_path().string(), err);
}

}  // namespace

std::string AlarmHistoryPath(const std::string& bootDir)
{
    const std::filesystem::path d = bootDir.empty() ? BootProject::DefaultDir() : bootDir;
    return (d / kFileName).string();
}

std::string AlarmHistoryPathFor(const std::string& bootDir, const std::string& storage,
                                const std::string& customPath,
                                const std::string& subdirectory)
{
    const std::filesystem::path baseDir = bootDir.empty() ? BootProject::DefaultDir() : bootDir;
    const std::string fileName = storage.empty()
                                     ? std::string(kFileName)
                                     : ("alarm_history_" + storage + ".jsonl");
    auto isSafeSubdir = [](const std::string& sub) -> bool {
        if (sub.empty()) return false;
        if (sub.find('\0') != std::string::npos || sub.find(':') != std::string::npos) return false;
        if (sub[0] == '/' || sub[0] == '\\') return false;
        const std::filesystem::path sp(sub);
        if (sp.is_absolute() || sp.has_root_name() || sp.has_root_directory()) return false;
        for (const auto& part : sp) {
            if (part == "..") return false;
        }
        return true;
    };
    const bool useSubdir = isSafeSubdir(subdirectory);
    if (!customPath.empty()) {
        std::filesystem::path cp(customPath);
        if (cp.is_relative()) cp = baseDir / cp;
        if (cp.extension() == ".jsonl") return cp.string();
        if (useSubdir) cp /= subdirectory;
        return (cp / fileName).string();
    }
    std::filesystem::path dir = baseDir;
    if (useSubdir) dir /= subdirectory;
    return (dir / fileName).string();
}

bool AppendAlarmHistoryFile(const std::string& path, const std::vector<AlarmEvent>& events,
                            std::string* err)
{
    if (path.empty()) {
        if (err != nullptr) *err = "报警历史路径为空";
        return false;
    }
    if (!EnsureParentDir(path, err)) return false;
    if (events.empty()) return true;

    std::ofstream f(path, std::ios::binary | std::ios::app);
    if (!f) {
        if (err != nullptr) *err = "无法打开报警历史文件: " + path;
        return false;
    }
    for (const auto& e : events) f << EventToJson(e).dump() << '\n';
    f.flush();
    if (!f) {
        if (err != nullptr) *err = "写报警历史失败: " + path;
        return false;
    }
    return true;
}

bool LoadAlarmHistoryFile(const std::string& path, AlarmHistoryLoad& out,
                          std::string* err, std::size_t maxRecords)
{
    const std::size_t cap = maxRecords == 0 ? AlarmEngine::kMaxEvents : maxRecords;
    out = AlarmHistoryLoad{};
    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || ec) {
        if (ec) {
            if (err != nullptr) *err = "无法访问报警历史文件: " + ec.message();
            return false;
        }
        return true;   // 首次运行：没有历史不是错误
    }
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        if (err != nullptr) *err = "无法打开报警历史文件: " + path;
        return false;
    }

    std::string line;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.find_first_not_of(" \t") == std::string::npos) continue;
        ++out.totalLines;
        AlarmEvent e;
        // 不抛异常：一行坏 JSON 只丢这一行，不能让整份历史读不出来
        const auto j = nlohmann::json::parse(line, nullptr, false);
        bool ok = false;
        if (!j.is_discarded()) {
            try {
                ok = EventFromJson(j, e);
            } catch (const std::exception&) {
                ok = false;   // 数值越界等类型异常同样按坏行处理
            }
        }
        if (!ok) {
            ++out.badLines;
            continue;
        }
        out.events.push_back(std::move(e));
    }
    if (f.bad() && !f.eof()) {
        if (err != nullptr) *err = "读报警历史文件失败: " + path;
        return false;
    }
    if (out.events.size() > cap)
        out.events.erase(out.events.begin(),
                         out.events.end() - static_cast<std::ptrdiff_t>(cap));
    return true;
}

bool RewriteAlarmHistoryFile(const std::string& path, const std::vector<AlarmEvent>& events,
                             std::string* err)
{
    if (path.empty()) {
        if (err != nullptr) *err = "报警历史路径为空";
        return false;
    }
    std::string text;
    for (const auto& e : events) text += EventToJson(e).dump() + '\n';
    return BootProject::SaveText(path, text, err);
}

bool ClearAlarmHistoryFile(const std::string& path, std::string* err)
{
    std::error_code ec;
    std::filesystem::remove(path, ec);
    if (ec) {
        if (err != nullptr) *err = "无法删除报警历史文件: " + ec.message();
        return false;
    }
    return true;
}

}  // namespace rt
}  // namespace ladderapp
