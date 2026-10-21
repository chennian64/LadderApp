#include "ladderapp/common/LibraryRepository.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "ladderapp/common/LibraryDoc.hpp"

namespace ladderapp {
namespace {

std::string EnvOrEmpty(const char* name)
{
    const char* v = std::getenv(name);
    return v == nullptr ? std::string() : std::string(v);
}

std::string Trim(const std::string& s)
{
    std::size_t b = 0;
    std::size_t e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

std::string Lower(const std::string& s)
{
    std::string low;
    low.reserve(s.size());
    for (unsigned char ch : s) low += static_cast<char>(std::tolower(ch));
    return low;
}

std::string Key(const std::string& name, const std::string& version)
{
    // \x1f is not a valid identifier character, so "A" + "B" and "AB" + "" cannot collide.
    return Lower(Trim(name)) + '\x1f' + Lower(Trim(version));
}

// File names must survive Windows (<>:"/\|?* are invalid). The hash keeps two
// different library names that sanitize to the same text from overwriting each other.
std::string SafeFilePart(const std::string& s)
{
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
        out += ok ? static_cast<char>(c) : '_';
    }
    return out.empty() ? std::string("library") : out;
}

std::string FnvHex(const std::string& s)
{
    unsigned int h = 2166136261u;
    for (unsigned char c : s) {
        h ^= c;
        h *= 16777619u;
    }
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%08x", h);
    return buf;
}

bool ReadFile(const std::filesystem::path& path, std::string& out, std::string& err)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        err = "无法打开文件";
        return false;
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

bool WriteFile(const std::filesystem::path& path, const std::string& text, std::string& err)
{
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) {
        err = "无法写入文件";
        return false;
    }
    f << text;
    if (!f.good()) {
        err = "写入失败";
        return false;
    }
    return true;
}

std::vector<LibraryRepoEntry> Scan(std::vector<std::string>* errors)
{
    std::vector<std::string> errs;
    std::vector<LibraryRepoEntry> out;
    const std::filesystem::path dir = LibraryRepositoryDir();
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) {
        if (errors != nullptr) errors->clear();
        return out;   // no repository yet = empty, not an error
    }
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) break;
        if (!entry.is_regular_file(ec)) continue;
        if (entry.path().extension() == ".ldlib") files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    std::vector<std::string> seen;
    for (const auto& f : files) {
        std::string text;
        std::string readErr;
        if (!ReadFile(f, text, readErr)) {
            errs.push_back(f.filename().string() + ": " + readErr);
            continue;
        }
        // Repository entries must be self-describing. LoadFromFile() falls back to the
        // file name when `library.name` is missing, which would turn our canonical
        // "Name__version__hash.ldlib" into a bogus library name on the next list.
        LibraryDoc lib;
        std::string err;
        if (!LibraryDoc::LoadFromString(text, lib, err)) {
            errs.push_back(f.filename().string() + ": " + err);
            continue;
        }
        const std::string name = Trim(lib.name);
        if (name.empty()) {
            errs.push_back(f.filename().string() + ": 没有库名（library.name）");
            continue;
        }
        const std::string key = Key(name, lib.version);
        if (std::find(seen.begin(), seen.end(), key) != seen.end()) {
            errs.push_back(f.filename().string() + ": 库「" + name + " " +
                           Trim(lib.version) + "」重复（同名同版本只保留第一份）");
            continue;
        }
        seen.push_back(key);
        LibraryRepoEntry e;
        e.name = name;
        e.version = Trim(lib.version);
        e.vendor = Trim(lib.vendor);
        e.description = Trim(lib.description);
        e.path = f.string();
        out.push_back(std::move(e));
    }
    std::sort(out.begin(), out.end(), [](const LibraryRepoEntry& a, const LibraryRepoEntry& b) {
        const std::string an = Lower(a.name);
        const std::string bn = Lower(b.name);
        if (an != bn) return an < bn;
        return Lower(a.version) < Lower(b.version);
    });
    if (errors != nullptr) *errors = std::move(errs);
    return out;
}

}  // namespace

std::string LibraryRepositoryDir()
{
    const std::string override = EnvOrEmpty("LADDERAPP_LIBRARY_REPO");
    if (!override.empty()) return override;
#ifdef _WIN32
    const std::string appdata = EnvOrEmpty("APPDATA");
    if (!appdata.empty())
        return (std::filesystem::path(appdata) / "LadderApp" / "LibraryRepository").string();
    return "LibraryRepository";
#else
    const std::string xdg = EnvOrEmpty("XDG_CONFIG_HOME");
    if (!xdg.empty())
        return (std::filesystem::path(xdg) / "LadderApp" / "LibraryRepository").string();
    const std::string home = EnvOrEmpty("HOME");
    if (!home.empty())
        return (std::filesystem::path(home) / ".config" / "LadderApp" /
                "LibraryRepository")
            .string();
    return "LibraryRepository";
#endif
}

std::vector<LibraryRepoEntry> ListLibraryRepository(std::vector<std::string>* errors)
{
    return Scan(errors);
}

bool InstallLibraryToRepository(const std::string& file, std::string& err,
                                bool replace)
{
    err.clear();
    std::string text;
    if (!ReadFile(file, text, err)) {
        err = "无法读取 " + file + "：" + err;
        return false;
    }
    LibraryDoc lib;
    if (!LibraryDoc::LoadFromString(text, lib, err)) {
        err = "库文件无效：" + err;
        return false;
    }
    const std::string name = Trim(lib.name);
    if (name.empty()) {
        err = "库文件没有库名（library.name），存储库要求自描述";
        return false;
    }
    if (lib.pous.empty() && Trim(lib.stTypes).empty() && lib.globals.empty()) {
        err = "库「" + name + "」里没有功能块/函数、类型或全局变量，未安装";
        return false;
    }
    const std::string version = Trim(lib.version);
    const std::string key = Key(name, version);

    // Same name + version already installed: refuse unless the caller asked to replace.
    // Version identity is the written text (case-insensitive), the same rule the list
    // and uninstall use -- "1.2" and "1.2.0.0" are different repository entries.
    std::vector<LibraryRepoEntry> existing = Scan(nullptr);
    std::vector<std::filesystem::path> same;
    for (const auto& e : existing) {
        if (Key(e.name, e.version) == key) same.push_back(e.path);
    }
    if (!same.empty() && !replace) {
        err = "存储库里已经有「" + name + " " + version + "」，未重复安装";
        return false;
    }

    const std::filesystem::path dir = LibraryRepositoryDir();
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec) {
        err = "无法创建库存储库目录：" + dir.string();
        return false;
    }
    // Replace removes every copy declaring the same key (including hand-made duplicates);
    // otherwise the next list would keep showing the old description.
    for (const auto& p : same) {
        std::filesystem::remove(p, ec);
        if (ec) {
            err = "无法替换旧文件 " + p.string() + "：" + ec.message();
            return false;
        }
    }
    const std::filesystem::path dst =
        dir / (SafeFilePart(name) + (version.empty() ? std::string() : "__" +
                                                               SafeFilePart(version)) +
               "__" + FnvHex(key) + ".ldlib");
    std::filesystem::remove(dst, ec);   // orphan with the same key but unreadable content
    ec.clear();
    // Write the text we parsed rather than copying the source file: the source may be
    // the repository's own canonical file (replace = re-install from the repository),
    // and that file was just removed together with its duplicates.
    std::string writeErr;
    if (!WriteFile(dst, text, writeErr)) {
        err = "无法写入 " + dst.string() + "：" + writeErr;
        return false;
    }
    return true;
}

bool UninstallLibraryFromRepository(const std::string& name, const std::string& version,
                                    std::string& err)
{
    err.clear();
    const std::string want = Key(name, version);
    const std::filesystem::path dir = LibraryRepositoryDir();
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) {
        err = "库存储库里没有「" + name + " " + version + "」";
        return false;
    }
    int removed = 0;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) break;
        if (!entry.is_regular_file(ec)) continue;
        if (entry.path().extension() != ".ldlib") continue;
        LibraryDoc lib;
        std::string parseErr;
        // A file that does not parse cannot own the key; leave it alone.
        if (!LibraryDoc::LoadFromFile(entry.path().string(), lib, parseErr)) continue;
        if (Key(lib.name, lib.version) != want) continue;
        std::filesystem::remove(entry.path(), ec);
        if (ec) {
            err = "无法删除 " + entry.path().string() + "：" + ec.message();
            return false;
        }
        ++removed;
    }
    if (removed == 0) {
        err = "库存储库里没有「" + name + " " + version + "」";
        return false;
    }
    return true;
}

}  // namespace ladderapp
