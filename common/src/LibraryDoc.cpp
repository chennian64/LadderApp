#include "ladderapp/common/LibraryDoc.hpp"

#include "ladderapp/common/LibraryVersion.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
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

// 只在这里用一次（自依赖判定）：名字两侧的空格在界面上看不出来，不 Trim 的话
// " LibA" 会被当成另一个库，报出来的错指向一个不存在的名字。
std::string TrimAscii(const std::string& s)
{
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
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
    if (!dependencies.empty()) {
        nlohmann::json deps = nlohmann::json::array();
        for (const auto& d : dependencies) {
            nlohmann::json dj;
            dj["name"] = d.name;
            if (!d.constraint.empty()) dj["constraint"] = d.constraint;
            deps.push_back(std::move(dj));
        }
        meta["dependencies"] = std::move(deps);
    }
    if (!params.empty()) {
        nlohmann::json parr = nlohmann::json::array();
        for (const auto& lp : params) {
            nlohmann::json pj;
            pj["name"] = lp.name;
            if (!lp.type.empty()) pj["type"] = lp.type;
            pj["defaultValue"] = lp.defaultValue;
            pj["value"] = lp.value;
            if (!lp.description.empty()) pj["description"] = lp.description;
            parr.push_back(std::move(pj));
        }
        meta["params"] = std::move(parr);
    }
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
        if (m.contains("dependencies")) {
            const nlohmann::json& deps = m.at("dependencies");
            if (!deps.is_array()) {
                err = "ldlib.library.dependencies: must be array";
                return false;
            }
            for (const auto& dj : deps) {
                if (!dj.is_object()) {
                    err = "ldlib.library.dependencies[]: must be object";
                    return false;
                }
                LibraryDep d;
                if (dj.contains("name") && dj.at("name").is_string())
                    d.name = dj.at("name").get<std::string>();
                if (dj.contains("constraint") && dj.at("constraint").is_string())
                    d.constraint = dj.at("constraint").get<std::string>();
                // 没写库名的依赖条目直接丢掉：说不出依赖谁的条目没有校验价值，
                // 而导入期又不会因为"这条坏了"把整个库拒掉（那是 .ldlib 的小伤残）。
                if (!d.name.empty()) out.dependencies.push_back(std::move(d));
            }
        }
        if (m.contains("params") && !m.at("params").is_null()) {
            const nlohmann::json& parr = m.at("params");
            if (!parr.is_array()) {
                err = "ldlib.library.params: must be array";
                return false;
            }
            for (const auto& pj : parr) {
                if (!pj.is_object()) {
                    err = "ldlib.library.params[]: must be object";
                    return false;
                }
                LibraryParam lp;
                if (pj.contains("name") && pj.at("name").is_string())
                    lp.name = pj.at("name").get<std::string>();
                if (lp.name.empty()) continue;
                if (pj.contains("type") && pj.at("type").is_string() && !pj.at("type").get<std::string>().empty())
                    lp.type = pj.at("type").get<std::string>();
                if (pj.contains("defaultValue") && pj.at("defaultValue").is_number_integer())
                    lp.defaultValue = pj.at("defaultValue").get<long long>();
                lp.value = lp.defaultValue;
                if (pj.contains("value") && pj.at("value").is_number_integer())
                    lp.value = pj.at("value").get<long long>();
                if (pj.contains("description") && pj.at("description").is_string())
                    lp.description = pj.at("description").get<std::string>();
                out.params.push_back(std::move(lp));
            }
        }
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
    std::ifstream f(std::filesystem::u8path(path), std::ios::binary);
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

const LibraryRef* FindLibrary(const ProjectDoc& doc, const std::string& name)
{
    for (const auto& l : doc.libraries)
        if (l.name == name) return &l;
    return nullptr;
}

bool ImportLibrary(const LibraryDoc& lib, const std::string& file, ProjectDoc& doc,
                   LibraryImportResult& rep, std::string& err,
                   const std::string& constraint)
{
    rep = LibraryImportResult{};
    if (lib.name.empty()) { err = "库文件没有库名（library.name）"; return false; }
    if (FindLibrary(doc, lib.name) != nullptr) {
        err = "库 " + lib.name + " 已经在工程中（更新请先删除该库再导入）";
        return false;
    }
    // 版本约束：不满足就整笔拒绝。约束串本身非法也算不满足（笔误当"任意"等于
    // 把约束静默作废），原因是 IsConstraintSatisfied 给的那句。
    {
        std::string why;
        if (!IsConstraintSatisfied(constraint, lib.version, why)) {
            err = "库 " + lib.name + " " + why + "（导入被拒绝）";
            return false;
        }
    }
    // 依赖闭包：库声明的每个依赖都必须在工程里已装载且满足各自约束。缺失项
    // 全部列出 —— 只报第一条的话用户要反复"添加->看报错->再添加"。
    {
        // 自依赖先单独拦：MissingLibraryDependencies 只看"doc 里有没有这个名字"，
        // 而导入期的 doc 里当然还没有这个库 —— 它只会报"缺少依赖库 X"，把人指向
        // "去把 X 装上"这条死路（X 就是它自己）。
        for (const auto& d : lib.dependencies) {
            if (TrimAscii(d.name) == lib.name) {
                err = "库 " + lib.name + " 声明依赖自己（ldlib.library.dependencies）";
                return false;
            }
        }
        const std::vector<std::string> missing =
            MissingLibraryDependencies(doc, lib.dependencies);
        if (!missing.empty()) {
            err = "库 " + lib.name + " 的依赖未满足：" + Join(missing, "；");
            return false;
        }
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
    ref.constraint = constraint;
    ref.dependencies = lib.dependencies;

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
    ref.params = lib.params;
    for (const auto& lp : ref.params) {
        if (lp.name.empty()) continue;
        bool synced = false;
        for (auto& g : doc.globals) {
            if (Upper(g.name) == Upper(lp.name)) {
                g.init = lp.value;
                synced = true;
                break;
            }
        }
        if (!synced) {
            VarDecl v;
            v.name = lp.name;
            v.type = lp.type.empty() ? "DINT" : lp.type;
            v.cls = "VAR_GLOBAL";
            v.init = lp.value;
            v.comment = lp.description;
            doc.globals.push_back(std::move(v));
            ref.globals.push_back(lp.name);
            rep.globals.push_back(lp.name);
        }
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

// 更新库 = 删旧 + 导新，但对外必须是一笔：在副本上做，成功了才写回。
bool UpdateLibrary(ProjectDoc& doc, const std::string& name, const LibraryDoc& lib,
                   const std::string& file, LibraryImportResult& rep, std::string& err)
{
    const LibraryRef* old = FindLibrary(doc, name);
    if (old == nullptr) {
        err = "工程里没有库 " + name + "（更新前请先添加）";
        return false;
    }
    const std::string keepConstraint = old->constraint;
    const std::vector<LibraryParam> oldParams = old->params;
    ProjectDoc staged = doc;
    RemoveLibrary(staged, name);
    if (!ImportLibrary(lib, file, staged, rep, err, keepConstraint)) {
        // staged 是副本，doc 一字未动 —— 这就是"更新失败不留半个库"的实现方式
        return false;
    }
    // 更新库后保留用户原先修改过的同名库参数覆写值
    if (!oldParams.empty()) {
        for (auto& l : staged.libraries) {
            if (l.name != lib.name) continue;
            bool anyOverride = false;
            for (auto& np : l.params) {
                for (const auto& op : oldParams) {
                    if (Upper(op.name) == Upper(np.name) && op.value != op.defaultValue) {
                        np.value = op.value;
                        anyOverride = true;
                        break;
                    }
                }
            }
            if (anyOverride) {
                std::string perr;
                ApplyLibraryParams(staged, l.name, l.params, perr);
            }
            break;
        }
    }
    doc = std::move(staged);
    return true;
}

bool ApplyLibraryParams(ProjectDoc& doc, const std::string& libName,
                        const std::vector<LibraryParam>& params, std::string& err)
{
    auto it = std::find_if(doc.libraries.begin(), doc.libraries.end(),
                           [&](const LibraryRef& l) { return Upper(l.name) == Upper(libName); });
    if (it == doc.libraries.end()) {
        err = "工程里没有库 " + libName;
        return false;
    }
    it->params = params;
    for (const auto& lp : params) {
        if (lp.name.empty()) continue;
        bool found = false;
        for (auto& g : doc.globals) {
            if (Upper(g.name) == Upper(lp.name)) {
                g.init = lp.value;
                found = true;
                break;
            }
        }
        if (!found) {
            VarDecl v;
            v.name = lp.name;
            v.type = lp.type.empty() ? "DINT" : lp.type;
            v.cls = "VAR_GLOBAL";
            v.init = lp.value;
            v.comment = lp.description;
            doc.globals.push_back(std::move(v));
            if (std::find_if(it->globals.begin(), it->globals.end(),
                             [&](const std::string& gn) { return Upper(gn) == Upper(lp.name); }) ==
                it->globals.end()) {
                it->globals.push_back(lp.name);
            }
        }
    }
    err.clear();
    return true;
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
