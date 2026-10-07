#include "ladderapp/common/LibraryDoc.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <set>
#include <sstream>
#include <utility>

namespace ladderapp {
namespace {

bool IdentChar(char c)
{
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

std::string Upper(const std::string& s)
{
    std::string u;
    u.reserve(s.size());
    for (char c : s) u.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
    return u;
}

// 源文本里 [pos, pos+len) 处的标识符 token 之后的类型名（TYPE 关键字后第一个
// 标识符）；IEC 允许 TYPE 与名字之间有注释，所以跳注释/空白。
std::string TypeNameAt(const std::string& src, size_t pos, size_t len)
{
    const size_t n = src.size();
    size_t i = pos + len;
    while (i < n) {
        if (src[i] == '(' && i + 1 < n && src[i + 1] == '*') {
            size_t e = src.find("*)", i + 2);
            i = (e == std::string::npos) ? n : e + 2;
            continue;
        }
        if (std::isspace(static_cast<unsigned char>(src[i]))) { ++i; continue; }
        break;
    }
    if (i >= n || !IdentChar(src[i])) return {};
    size_t j = i;
    while (j < n && IdentChar(src[j])) ++j;
    return src.substr(i, j - i);
}

// TYPE ... END_TYPE 源文本切成 {类型名, 块文本}。注释与 '字符字面量' 里的
// TYPE/END_TYPE 不算关键字；未闭合的尾部按无名块整段返回 —— 删块重组时原样拼回，
// 不吞用户手写的文本。
void SplitTypeBlocks(const std::string& src,
                     std::vector<std::pair<std::string, std::string>>& out)
{
    const size_t n = src.size();
    size_t i = 0;
    size_t start = std::string::npos;
    while (i < n) {
        const char c = src[i];
        if (c == '(' && i + 1 < n && src[i + 1] == '*') {
            size_t e = src.find("*)", i + 2);
            i = (e == std::string::npos) ? n : e + 2;
            continue;
        }
        if (c == '/' && i + 1 < n && src[i + 1] == '/') {
            size_t e = src.find('\n', i + 2);
            i = (e == std::string::npos) ? n : e + 1;
            continue;
        }
        if (c == '\'') {
            ++i;
            while (i < n && src[i] != '\'') ++i;
            if (i < n) ++i;
            continue;
        }
        if (IdentChar(c)) {
            size_t j = i;
            while (j < n && IdentChar(src[j])) ++j;
            const std::string id = Upper(src.substr(i, j - i));
            if (id == "END_TYPE") {
                if (start != std::string::npos) {
                    const std::string name = TypeNameAt(src, start, 4);
                    out.emplace_back(name, src.substr(start, j - start));
                    start = std::string::npos;
                }
            } else if (id == "TYPE" && start == std::string::npos) {
                start = i;
            }
            i = j;
            continue;
        }
        ++i;
    }
    if (start != std::string::npos)
        out.emplace_back(std::string(), src.substr(start));
}

// 这个 POU 属于哪个已登记库（不属于任何库返回 nullptr）
const LibraryRef* LibraryOfPou(const ProjectDoc& doc, const std::string& pou)
{
    for (const auto& l : doc.libraries) {
        if (std::find(l.pous.begin(), l.pous.end(), pou) != l.pous.end()) return &l;
    }
    return nullptr;
}

std::string Join(const std::vector<std::string>& items, const char* sep)
{
    std::string s;
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) s += sep;
        s += items[i];
    }
    return s;
}

} // namespace

std::string LibraryDoc::SaveToString(std::string* err) const
{
    if (err) err->clear();
    // 复用工程序列化：pous/stTypes 原样进文件，再加 library 元数据段。
    // 工程读取器也能直接打开 .ldlib（format 3 + pous 子集），不复制序列化代码。
    ProjectDoc carrier;
    carrier.pous = pous;
    carrier.stTypes = stTypes;
    carrier.globals = globals;
    nlohmann::json j = carrier.ToJson();
    nlohmann::json meta;
    auto put = [&meta](const char* key, const std::string& v) {
        if (!v.empty()) meta[key] = v;
    };
    put("name", name);
    put("version", version);
    put("vendor", vendor);
    put("description", description);
    j["library"] = std::move(meta);
    try {
        return j.dump(2);
    } catch (const std::exception& e) {
        if (err) *err = std::string("ldlib dump: ") + e.what();
        return {};
    }
}

bool LibraryDoc::LoadFromString(const std::string& text, LibraryDoc& out, std::string& err)
{
    nlohmann::json j;
    try {
        j = nlohmann::json::parse(text);
    } catch (const nlohmann::json::parse_error& e) {
        err = std::string("ldlib: json parse error: ") + e.what();
        return false;
    }
    if (!j.is_object()) { err = "ldlib: not an object"; return false; }
    const auto meta = j.find("library");
    if (meta != j.end() && !meta->is_object()) {
        err = "ldlib.library: must be object";
        return false;
    }
    bool hasPous = j.contains("pous") && j.at("pous").is_array() && !j.at("pous").empty();
    if (meta == j.end() && !hasPous) {
        err = "ldlib: 既没有 library 元数据也没有 pous 段，不是库文件";
        return false;
    }
    if (meta != j.end()) {
        const auto& m = *meta;
        auto readMeta = [&m](const char* key, std::string& dst) {
            if (m.contains(key) && m.at(key).is_string()) dst = m.at(key).get<std::string>();
        };
        readMeta("name", out.name);
        readMeta("version", out.version);
        readMeta("vendor", out.vendor);
        readMeta("description", out.description);
    }
    // pous/stTypes 借工程读取器（同一套字段定义，不复制）
    ProjectDoc carrier;
    if (!ProjectDoc::FromJson(j, carrier, err)) return false;
    out.pous = std::move(carrier.pous);
    out.stTypes = std::move(carrier.stTypes);
    out.globals = std::move(carrier.globals);
    err.clear();
    return true;
}

bool LibraryDoc::LoadFromFile(const std::string& path, LibraryDoc& out, std::string& err)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) { err = "cannot open file: " + path; return false; }
    std::ostringstream ss;
    ss << f.rdbuf();
    if (!LoadFromString(ss.str(), out, err)) return false;
    // 库名兜底：文件没写 library.name 时用文件名主干（手写/裁剪过的库文件常见）
    if (out.name.empty()) {
        const size_t slash = path.find_last_of("/\\");
        const std::string base = (slash == std::string::npos) ? path : path.substr(slash + 1);
        const size_t dot = base.find_last_of('.');
        out.name = (dot == std::string::npos || dot == 0) ? base : base.substr(0, dot);
    }
    return true;
}

bool LibraryDoc::SaveToFile(const std::string& path, std::string& err) const
{
    const std::string text = SaveToString(&err);
    if (!err.empty()) return false;
    std::ofstream f(path, std::ios::binary);
    if (!f) { err = "cannot open file for writing: " + path; return false; }
    f << text;
    if (!f.good()) { err = "write failed: " + path; return false; }
    err.clear();
    return true;
}

const LibraryRef* FindLibrary(const ProjectDoc& doc, const std::string& name)
{
    for (const auto& l : doc.libraries)
        if (l.name == name) return &l;
    return nullptr;
}

bool ImportLibrary(const LibraryDoc& lib, const std::string& file, ProjectDoc& doc,
                   LibraryImportResult& rep, std::string& err)
{
    rep = LibraryImportResult{};
    if (lib.name.empty()) { err = "库文件没有库名（library.name）"; return false; }
    if (FindLibrary(doc, lib.name) != nullptr) {
        err = "库 " + lib.name + " 已经在工程中（更新请先删除该库再导入）";
        return false;
    }
    // 重名预检（整体拒绝）：POU 名对工程全部 POU，TYPE 名对 stTypes 已声明名。
    // 与工程自有代码同名的块静默跳过，调用方会悄悄连到另一个定义上；半进来的库
    // 也撤不干净（删除时只按台账删），所以整笔不生效。
    std::vector<std::string> clashes;
    for (const auto& p : lib.pous)
        if (doc.FindPou(p.name) != nullptr) clashes.push_back("POU " + p.name);
    for (const auto& g : lib.globals) {
        const bool exists = std::any_of(doc.globals.begin(), doc.globals.end(),
                                        [&](const VarDecl& v) { return v.name == g.name; });
        if (exists) clashes.push_back("全局变量 " + g.name);
    }
    {
        std::set<std::string> declared;
        for (const auto& n : DeclaredTypeNames(doc.stTypes)) declared.insert(Upper(n));
        for (const auto& n : DeclaredTypeNames(lib.stTypes))
            if (declared.count(Upper(n)) != 0) clashes.push_back("TYPE " + n);
    }
    if (!clashes.empty()) {
        err = "库 " + lib.name + " 与工程已有定义重名：" + Join(clashes, "、");
        return false;
    }

    LibraryRef ref;
    ref.name = lib.name;
    ref.version = lib.version;
    ref.vendor = lib.vendor;
    ref.file = file;

    for (const auto& p : lib.pous) {
        // 分组（文件夹）是导出方工程的组织方式，对导入方没有意义：一律落根目录，
        // 由用户自己拖进本工程的分组里。不清的话 AllFolderPaths 会按 POU 的 group
        // 前缀凭空造出导出方那套文件夹（台账里根本没有它们）。
        ladderapp::PouDoc imported = p;
        imported.group.clear();
        doc.pous.push_back(std::move(imported));
        ref.pous.push_back(p.name);
        rep.pous.push_back(p.name);
    }

    for (const auto& g : lib.globals) {
        doc.globals.push_back(g);
        ref.globals.push_back(g.name);
        rep.globals.push_back(g.name);
    }

    if (!lib.stTypes.empty()) {
        std::string add;
        std::vector<std::pair<std::string, std::string>> blocks;
        SplitTypeBlocks(lib.stTypes, blocks);
        for (const auto& [name, block] : blocks) {
            if (name.empty()) continue;   // 未闭合的声明块（库文件本身坏了）
            if (!add.empty()) add += '\n';
            add += block;
            ref.types.push_back(name);
            rep.types.push_back(name);
        }
        if (!add.empty()) {
            if (!doc.stTypes.empty() && doc.stTypes.back() != '\n') doc.stTypes += '\n';
            doc.stTypes += add;
            doc.stTypes += '\n';
        }
    }

    doc.libraries.push_back(std::move(ref));
    return true;
}

void RemoveLibrary(ProjectDoc& doc, const std::string& name)
{
    auto it = std::find_if(doc.libraries.begin(), doc.libraries.end(),
                           [&](const LibraryRef& l) { return l.name == name; });
    if (it == doc.libraries.end()) return;
    const std::vector<std::string> pous = it->pous;
    const std::vector<std::string> types = it->types;
    const std::vector<std::string> globals = it->globals;
    doc.libraries.erase(it);
    // 台账已删：仍被别的库登记的 POU/TYPE 不动（import 禁止同名，正常不会发生）
    doc.pous.erase(std::remove_if(doc.pous.begin(), doc.pous.end(),
                                  [&](const PouDoc& p) {
                                      return LibraryOfPou(doc, p.name) == nullptr &&
                                          std::find(pous.begin(), pous.end(), p.name) != pous.end();
                                  }),
                   doc.pous.end());
    RemoveTypeBlocks(doc.stTypes, types);
    // 全局变量同名即同源（import 已禁止重名），按台账名反删
    if (!globals.empty()) {
        doc.globals.erase(std::remove_if(doc.globals.begin(), doc.globals.end(),
                                         [&](const VarDecl& v) {
                                             return std::find(globals.begin(), globals.end(),
                                                              v.name) != globals.end();
                                         }),
                          doc.globals.end());
    }
}

std::vector<std::string> DeclaredTypeNames(const std::string& stTypes)
{
    std::vector<std::string> names;
    std::set<std::string> seen;
    std::vector<std::pair<std::string, std::string>> blocks;
    SplitTypeBlocks(stTypes, blocks);
    for (const auto& [name, block] : blocks) {
        if (name.empty()) continue;
        const std::string key = Upper(name);
        if (seen.insert(key).second) names.push_back(name);
    }
    return names;
}

void RemoveTypeBlocks(std::string& stTypes, const std::vector<std::string>& names)
{
    if (names.empty() || stTypes.empty()) return;
    std::set<std::string> rm;
    for (const auto& n : names) rm.insert(Upper(n));
    std::vector<std::pair<std::string, std::string>> blocks;
    SplitTypeBlocks(stTypes, blocks);
    std::string kept;
    for (const auto& [name, block] : blocks) {
        if (!name.empty() && rm.count(Upper(name)) != 0) continue;
        if (!kept.empty()) kept += '\n';
        kept += block;
    }
    stTypes = kept;
}

std::string SelectTypeBlocks(const std::string& stTypes, const std::vector<std::string>& names)
{
    if (names.empty() || stTypes.empty()) return {};
    std::set<std::string> want;
    for (const auto& n : names) want.insert(Upper(n));
    std::vector<std::pair<std::string, std::string>> blocks;
    SplitTypeBlocks(stTypes, blocks);
    std::string out;
    for (const auto& [name, block] : blocks) {
        if (name.empty() || want.count(Upper(name)) == 0) continue;
        if (!out.empty()) out += '\n';
        out += block;
    }
    return out;
}

} // namespace ladderapp
