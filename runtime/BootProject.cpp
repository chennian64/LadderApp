#include "BootProject.h"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace ladderapp {
namespace rt {

std::string BootProject::DefaultDir() { return "boot"; }
std::string BootProject::ProjectName() { return "boot_project.ldproj"; }
std::string BootProject::RetainName() { return "boot_retain.json"; }
std::string BootProject::PersistentName() { return "boot_persistent.json"; }

std::string BootProject::ProjectPath(const std::string& dir) {
    const std::filesystem::path d = dir.empty() ? DefaultDir() : dir;
    return (d / ProjectName()).string();
}

std::string BootProject::RetainPath(const std::string& dir) {
    const std::filesystem::path d = dir.empty() ? DefaultDir() : dir;
    return (d / RetainName()).string();
}

std::string BootProject::PersistentPath(const std::string& dir) {
    const std::filesystem::path d = dir.empty() ? DefaultDir() : dir;
    return (d / PersistentName()).string();
}

bool BootProject::EnsureDir(const std::string& dir, std::string* err) {
    const std::string d = dir.empty() ? DefaultDir() : dir;
    std::error_code ec;
    std::filesystem::create_directories(d, ec);
    if (ec) {
        if (err != nullptr) *err = "无法创建启动工程目录 " + d + ": " + ec.message();
        return false;
    }
    return true;
}

bool BootProject::SaveText(const std::string& path, const std::string& text,
                           std::string* err) {
    if (path.empty()) {
        if (err != nullptr) *err = "启动工程路径为空";
        return false;
    }
    std::error_code ec;
    const std::filesystem::path p = std::filesystem::u8path(path);
    if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
    if (ec) {
        if (err != nullptr) *err = "无法创建目录: " + ec.message();
        return false;
    }
    // 同卷内的临时文件：确保替换过程原子，不会在断电或并发读时留下半截文件
    const std::filesystem::path tmp = std::filesystem::u8path(path + ".tmp");
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) {
            if (err != nullptr) *err = "无法写临时文件: " + path + ".tmp";
            return false;
        }
        f.write(text.data(), static_cast<std::streamsize>(text.size()));
        f.flush();
        if (!f) {
            if (err != nullptr) *err = "写临时文件失败: " + path + ".tmp";
            std::filesystem::remove(tmp, ec);
            return false;
        }
    }
#ifdef _WIN32
    // 先把临时文件缓冲区刷进物理磁盘，再原位原子替换目标文件（不先删目标，防止断电丢文件）
    HANDLE hf = ::CreateFileW(tmp.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hf != INVALID_HANDLE_VALUE) {
        ::FlushFileBuffers(hf);
        ::CloseHandle(hf);
    }
    if (!::MoveFileExW(tmp.c_str(), p.c_str(),
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        const DWORD winErr = ::GetLastError();
        std::filesystem::remove(tmp, ec);
        if (err != nullptr)
            *err = "启动工程原子落盘失败 (WinError " + std::to_string(winErr) + ")";
        return false;
    }
#else
    std::filesystem::rename(tmp, p, ec);
    if (ec) {
        std::filesystem::remove(tmp, ec);
        if (err != nullptr) *err = "启动工程落盘失败: " + ec.message();
        return false;
    }
#endif
    return true;
}

bool BootProject::LoadText(const std::string& path, std::string& text, std::string* err) {
    std::error_code ec;
    const std::filesystem::path p = std::filesystem::u8path(path);
    if (!std::filesystem::exists(p, ec) || ec) {
        if (err != nullptr) *err = "启动工程不存在: " + path;
        return false;
    }
    std::ifstream f(p, std::ios::binary);
    if (!f) {
        if (err != nullptr) *err = "无法读启动工程: " + path;
        return false;
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    if (f.bad()) {
        if (err != nullptr) *err = "读启动工程失败: " + path;
        return false;
    }
    text = ss.str();
    if (text.empty()) {
        if (err != nullptr) *err = "启动工程为空: " + path;
        return false;
    }
    return true;
}

namespace {
// 值形态 -> JSON。kind 单独存一份，回读时才知道该往哪个成员里放。
nlohmann::json ValueToJson(const IrValue& v) {
    nlohmann::json j = nlohmann::json::object();
    if (v.IsStr()) {
        j["k"] = "str";
        j["v"] = v.s;
    } else if (v.IsReal()) {
        j["k"] = "real";
        j["v"] = v.d;
    } else {
        j["k"] = "int";
        j["v"] = v.i;
    }
    return j;
}

bool JsonToValue(const nlohmann::json& j, IrValue& out) {
    if (!j.is_object()) return false;
    const std::string k = j.value("k", std::string());
    if (k == "int") {
        out = IrValue(j.value("v", static_cast<long long>(0)));
        return true;
    }
    if (k == "real") {
        out = IrValue::FromReal(j.value("v", 0.0));
        return true;
    }
    if (k == "str") {
        out = IrValue::FromStr(j.value("v", std::string()));
        return true;
    }
    return false;
}
}  // namespace

bool BootProject::SaveRetain(const std::string& path,
                             const std::map<std::string, IrValue>& values,
                             std::string* err) {
    nlohmann::json root = nlohmann::json::object();
    root["version"] = 1;
    nlohmann::json vars = nlohmann::json::object();
    for (const auto& kv : values) vars[kv.first] = ValueToJson(kv.second);
    root["vars"] = std::move(vars);
    return SaveText(path, root.dump(2) + "\n", err);
}

bool BootProject::LoadRetain(const std::string& path,
                             std::map<std::string, IrValue>& values,
                             std::string* err) {
    std::string text;
    if (!LoadText(path, text, err)) return false;
    const nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        if (err != nullptr) *err = "保持区文件损坏（不是合法 JSON）: " + path;
        return false;
    }
    const auto vars = j.find("vars");
    if (vars == j.end() || !vars->is_object()) {
        if (err != nullptr) *err = "保持区文件缺少 vars 对象: " + path;
        return false;
    }
    std::map<std::string, IrValue> out;
    for (auto it = vars->begin(); it != vars->end(); ++it) {
        IrValue v;
        if (!JsonToValue(it.value(), v)) {
            if (err != nullptr)
                *err = "保持区变量形态无法识别: " + it.key() + "（文件: " + path + "）";
            return false;  // 整体放弃，不恢复一半
        }
        out.emplace(it.key(), std::move(v));
    }
    values = std::move(out);
    return true;
}

}  // namespace rt
}  // namespace ladderapp
