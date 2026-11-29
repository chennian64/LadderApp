#include "BootProject.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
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
    // 同一个路径的临时文件是固定名（path + ".tmp"）。写者有三个：后台持久化
    // 线程、设备服务客户端线程、退出时的最终落盘。并发 ofstream(trunc) 会互相
    // 截断，随后 rename 把残缺内容原子替换成正式文件 —— 原子替换只保证"不是
    // 半个文件"，不保证"内容是最后一次写的"。整个写-刷-换过程串行化。
    static std::mutex s_writeMtx;
    std::lock_guard<std::mutex> writeLk(s_writeMtx);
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
    if (hf == INVALID_HANDLE_VALUE) {
        const DWORD winErr = ::GetLastError();
        std::filesystem::remove(tmp, ec);
        if (err != nullptr)
            *err = "启动工程落盘打开临时文件失败 (WinError " + std::to_string(winErr) + ")";
        return false;
    }
    const BOOL flushed = ::FlushFileBuffers(hf);
    const DWORD flushErr = flushed ? 0 : ::GetLastError();
    ::CloseHandle(hf);
    if (!flushed) {
        std::filesystem::remove(tmp, ec);
        if (err != nullptr)
            *err = "启动工程落盘刷盘失败 (WinError " + std::to_string(flushErr) + ")";
        return false;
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
    {
        const int fd = ::open(tmp.c_str(), O_RDONLY);
        if (fd < 0) {
            std::filesystem::remove(tmp, ec);
            if (err != nullptr) *err = "启动工程落盘打开临时文件失败";
            return false;
        }
        const int syncRc = ::fsync(fd);
        ::close(fd);
        if (syncRc != 0) {
            std::filesystem::remove(tmp, ec);
            if (err != nullptr) *err = "启动工程落盘 fsync 失败";
            return false;
        }
    }
    std::filesystem::rename(tmp, p, ec);
    if (ec) {
        std::filesystem::remove(tmp, ec);
        if (err != nullptr) *err = "启动工程落盘失败: " + ec.message();
        return false;
    }
    {
        const std::filesystem::path dir = p.has_parent_path() ? p.parent_path() : std::filesystem::path(".");
        const int dfd = ::open(dir.c_str(), O_RDONLY | O_DIRECTORY);
        if (dfd >= 0) {
            (void)::fsync(dfd);
            ::close(dfd);
        }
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
        j["v"] = std::isfinite(v.d) ? v.d : 0.0;
    } else {
        j["k"] = "int";
        j["v"] = v.i;
    }
    return j;
}

bool JsonToValue(const nlohmann::json& j, IrValue& out) {
    if (!j.is_object() || !j.contains("k") || !j.at("k").is_string() || !j.contains("v"))
        return false;
    const std::string k = j.at("k").get<std::string>();
    const auto& vj = j.at("v");
    if (k == "int") {
        if (!vj.is_number_integer()) return false;
        out = IrValue(vj.get<long long>());
        return true;
    }
    if (k == "real") {
        if (!vj.is_number()) return false;
        const double d = vj.get<double>();
        out = IrValue::FromReal(std::isfinite(d) ? d : 0.0);
        return true;
    }
    if (k == "str") {
        if (!vj.is_string()) return false;
        out = IrValue::FromStr(vj.get<std::string>());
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
    try {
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
    } catch (const std::exception& ex) {
        if (err != nullptr)
            *err = std::string("读取保持区文件异常: ") + ex.what() + "（文件: " + path + "）";
        return false;
    }
}

}  // namespace rt
}  // namespace ladderapp
