#include "ladderapp/plctools/PlcToolEngine.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <regex>
#include <set>
#include <sstream>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

#include "ladderapp/common/IecExtLib.hpp"
#include "ladderapp/common/IecLib.hpp"
#include "ladderapp/common/StDecl.hpp"
#include "ladderapp/iec/CfcCompiler.hpp"
#include "ladderapp/iec/CfcModel.hpp"
#include "ladderapp/iec/FbdCompiler.hpp"
#include "ladderapp/iec/FbdModel.hpp"
#include "ladderapp/iec/IlEngine.hpp"
#include "ladderapp/iec/PlcOpenXml.hpp"
#include "ladderapp/iec/SfcCompiler.hpp"
#include "ladderapp/iec/SfcModel.hpp"
#include "ladderapp/st/StEngine.hpp"
#include "RuntimeEngine.h"

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace ladderapp {
namespace plctools {

namespace {

std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool ContainsICase(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return true;
    return ToLower(haystack).find(ToLower(needle)) != std::string::npos;
}

std::vector<std::string> SplitLines(const std::string& text) {
    std::vector<std::string> out;
    std::istringstream iss(text);
    std::string line;
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        out.push_back(line);
    }
    return out;
}

json VarDeclToJson(const VarDecl& v) {
    json j = {
        {"name", v.name},
        {"type", v.type},
        {"cls", v.cls},
        {"init", v.init}
    };
    if (!v.initText.empty()) j["initText"] = v.initText;
    if (!v.address.empty()) j["address"] = v.address;
    if (v.retain) j["retain"] = true;
    if (v.persistent) j["persistent"] = true;
    if (v.constant) j["constant"] = true;
    if (!v.access.empty()) j["access"] = v.access;
    if (!v.comment.empty()) j["comment"] = v.comment;
    if (!v.attrs.empty()) j["attrs"] = v.attrs;
    return j;
}

VarDecl JsonToVarDecl(const json& j) {
    VarDecl v;
    v.name = j.value("name", std::string());
    v.type = j.value("type", std::string("INT"));
    v.cls = j.value("cls", std::string("VAR"));
    v.init = j.value("init", 0LL);
    v.initText = j.value("initText", std::string());
    v.address = j.value("address", std::string());
    v.retain = j.value("retain", false);
    v.persistent = j.value("persistent", false);
    v.constant = j.value("constant", false);
    v.access = j.value("access", std::string());
    v.comment = j.value("comment", std::string());
    v.attrs = j.value("attrs", std::string());
    return v;
}

std::string ExtractHeaderSignature(const std::string& stSource) {
    std::istringstream iss(stSource);
    std::string line;
    std::string sig;
    int lines = 0;
    while (std::getline(iss, line) && lines < 18) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!sig.empty()) sig += "\n";
        sig += line;
        ++lines;
        if (ContainsICase(line, "END_VAR")) break;
    }
    return sig;
}

std::mutex& CerrCaptureMutex() {
    static std::mutex m;
    return m;
}

std::string MakeTempLdprojPath() {
    static std::atomic<uint64_t> counter{0};
    auto now = std::chrono::steady_clock::now().time_since_epoch().count();
#ifdef _WIN32
    int pid = _getpid();
#else
    int pid = static_cast<int>(getpid());
#endif
    uint64_t seq = counter.fetch_add(1, std::memory_order_relaxed);
    fs::path tmp = fs::temp_directory_path() /
        ("ladderapp_plctools_" + std::to_string(pid) + "_" + std::to_string(now) + "_" + std::to_string(seq) + ".ldproj");
    return tmp.string();
}

struct TempFileGuard {
    std::string path;
    explicit TempFileGuard(std::string p) : path(std::move(p)) {}
    ~TempFileGuard() {
        if (!path.empty()) {
            std::error_code ec;
            fs::remove(path, ec);
        }
    }
    TempFileGuard(const TempFileGuard&) = delete;
    TempFileGuard& operator=(const TempFileGuard&) = delete;
};

json StripUiLayoutFields(const json& node) {
    static const std::set<std::string> kUiKeys = {
        "x", "y", "w", "h", "width", "height", "pos", "rect", "bounds",
        "color", "bg", "bgColor", "fill", "stroke", "style", "font",
        "points", "waypoints", "route", "collapsed", "folded", "zoom",
        "scrollX", "scrollY", "grid"
    };
    if (node.is_object()) {
        json out = json::object();
        for (const auto& [k, v] : node.items()) {
            if (kUiKeys.count(k) > 0) continue;
            out[k] = StripUiLayoutFields(v);
        }
        return out;
    }
    if (node.is_array()) {
        json out = json::array();
        for (const auto& el : node) {
            out.push_back(StripUiLayoutFields(el));
        }
        return out;
    }
    return node;
}

// Replace identifier whole-word in ST/IL text (case-insensitive IEC identifiers)
int ReplaceIdentInText(std::string& text, const std::string& from, const std::string& to) {
    if (from.empty() || from == to) return 0;
    std::string escaped;
    for (char c : from) {
        if (std::string(".^$|()[]{}*+?\\").find(c) != std::string::npos) escaped += '\\';
        escaped += c;
    }
    std::regex re("\\b" + escaped + "\\b", std::regex::icase);
    int count = 0;
    std::string result;
    std::sregex_iterator it(text.begin(), text.end(), re), end;
    size_t lastPos = 0;
    for (; it != end; ++it) {
        result.append(text, lastPos, static_cast<size_t>(it->position()) - lastPos);
        result.append(to);
        lastPos = static_cast<size_t>(it->position() + it->length());
        ++count;
    }
    result.append(text, lastPos, std::string::npos);
    if (count > 0) text = std::move(result);
    return count;
}

int ReplaceIdentInJsonStrings(json& node, const std::string& from, const std::string& to,
                              const std::string& parentKey = {}) {
    static const std::set<std::string> kSkipKeys = {
        "id", "uuid", "guid", "type", "kind", "op", "opcode", "lang", "language",
        "comment", "title", "description", "color", "style", "format", "version",
        "qualifier", "pin", "port", "fromPin", "toPin"
    };
    int count = 0;
    if (node.is_string()) {
        if (!parentKey.empty() && kSkipKeys.count(ToLower(parentKey)) > 0) return 0;
        std::string s = node.get<std::string>();
        int c = ReplaceIdentInText(s, from, to);
        if (c > 0) {
            node = s;
            count += c;
        }
    } else if (node.is_array()) {
        for (auto& el : node) count += ReplaceIdentInJsonStrings(el, from, to, parentKey);
    } else if (node.is_object()) {
        for (auto& [k, v] : node.items()) count += ReplaceIdentInJsonStrings(v, from, to, k);
    }
    return count;
}

// Simple line diff (LCS-based) for plc_diff_preview
json ComputeLineDiff(const std::string& before, const std::string& after) {
    auto a = SplitLines(before);
    auto b = SplitLines(after);
    const size_t n = a.size(), m = b.size();
    std::vector<std::vector<int>> dp(n + 1, std::vector<int>(m + 1, 0));
    for (size_t i = n; i-- > 0;) {
        for (size_t j = m; j-- > 0;) {
            if (a[i] == b[j]) dp[i][j] = dp[i + 1][j + 1] + 1;
            else dp[i][j] = std::max(dp[i + 1][j], dp[i][j + 1]);
        }
    }
    int additions = 0, deletions = 0;
    std::ostringstream unified;
    size_t i = 0, j = 0;
    while (i < n || j < m) {
        if (i < n && j < m && a[i] == b[j]) {
            unified << "  " << a[i] << "\n";
            ++i; ++j;
        } else if (j < m && (i == n || dp[i][j + 1] >= dp[i + 1][j])) {
            unified << "+ " << b[j] << "\n";
            ++additions;
            ++j;
        } else {
            unified << "- " << a[i] << "\n";
            ++deletions;
            ++i;
        }
    }
    return {
        {"additions", additions},
        {"deletions", deletions},
        {"changed", (additions > 0 || deletions > 0)},
        {"unified", unified.str()}
    };
}

}  // namespace

PlcToolEngine::PlcToolEngine(std::string defaultProjectPath)
    : defaultProjectPath_(std::move(defaultProjectPath)) {}

std::vector<PlcToolDef> PlcToolEngine::ToolDefinitions() {
    auto propStr = [](const std::string& desc) -> json {
        return {{"type", "string"}, {"description", desc}};
    };
    auto propBool = [](const std::string& desc) -> json {
        return {{"type", "boolean"}, {"description", desc}};
    };
    auto propInt = [](const std::string& desc) -> json {
        return {{"type", "integer"}, {"description", desc}};
    };

    return {
        {
            "plc_project_overview",
            "Read a LadderApp PLC project overview: POU roster (ST/IL/LD/FBD/SFC/CFC), tasks, EtherCAT axes/IO, globals, and libraries.",
            {
                {"type", "object"},
                {"properties", {
                    {"project_path", propStr("Optional path to .ldproj file (omitted to use active editor project or default project).")}
                }}
            },
            true
        },
        {
            "plc_read_pou",
            "Read full contents of a PLC POU by name (ST/IL source text + variable declarations, or LD/FBD/SFC/CFC JSON + vars), or special targets '__types__' (stTypes) / '__config__' (configText).",
            {
                {"type", "object"},
                {"properties", {
                    {"project_path", propStr("Optional .ldproj path.")},
                    {"pou_name", propStr("POU name, or '__types__' / '__config__'.")},
                    {"include_raw_json", propBool("For graphical POUs (ld/fbd/sfc/cfc), include raw JSON payload (default true).")}
                }},
                {"required", json::array({"pou_name"})}
            },
            true
        },
        {
            "plc_list_symbols",
            "List all visible PLC symbols (globals, POU vars, EtherCAT axes & derived status vars, IO bits) with optional keyword filter.",
            {
                {"type", "object"},
                {"properties", {
                    {"project_path", propStr("Optional .ldproj path.")},
                    {"keyword", propStr("Optional case-insensitive substring filter.")}
                }}
            },
            true
        },
        {
            "plc_get_diagnostics",
            "Get current PLC compiler/editor diagnostics for the project.",
            {
                {"type", "object"},
                {"properties", {
                    {"project_path", propStr("Optional .ldproj path.")}
                }}
            },
            true
        },
        {
            "plc_write_pou_text",
            "Create or update a text POU (ST or IL), or update '__types__' / '__config__'. Automatically runs a compile check and returns diagnostics.",
            {
                {"type", "object"},
                {"properties", {
                    {"project_path", propStr("Optional .ldproj path.")},
                    {"pou_name", propStr("Target POU name (or '__types__' / '__config__').")},
                    {"language", propStr("POU language when creating new POU: 'st' or 'il' (default 'st').")},
                    {"kind", propStr("POU kind when creating: 'PROGRAM', 'FUNCTION_BLOCK', 'FUNCTION', or 'INTERFACE' (default 'PROGRAM').")},
                    {"text", propStr("Full replacement source text.")},
                    {"start_line", propInt("Optional 1-based start line for partial line-range replacement.")},
                    {"end_line", propInt("Optional 1-based inclusive end line for partial line-range replacement.")},
                    {"auto_check", propBool("Run compile check after writing (default true).")}
                }},
                {"required", json::array({"pou_name", "text"})}
            },
            false
        },
        {
            "plc_edit_vars",
            "Add, update, or delete variable declarations in a POU's variable table or in project globals (pou_name='__globals__').",
            {
                {"type", "object"},
                {"properties", {
                    {"project_path", propStr("Optional .ldproj path.")},
                    {"pou_name", propStr("POU name, or '__globals__' for global variables.")},
                    {"action", propStr("One of 'upsert', 'delete', or 'replace_all'.")},
                    {"vars", {
                        {"type", "array"},
                        {"description", "Array of variable objects {name, type, cls, initText, address, retain, persistent, constant, comment}."},
                        {"items", {{"type", "object"}}}
                    }}
                }},
                {"required", json::array({"pou_name", "action", "vars"})}
            },
            false
        },
        {
            "plc_rename_var",
            "Rename a PLC variable and rewrite references across the target POU or entire project.",
            {
                {"type", "object"},
                {"properties", {
                    {"project_path", propStr("Optional .ldproj path.")},
                    {"from", propStr("Current variable name.")},
                    {"to", propStr("New variable name.")},
                    {"scope_pou", propStr("Optional POU name to scope local variable rename (empty = project-wide).")}
                }},
                {"required", json::array({"from", "to"})}
            },
            false
        },
        {
            "plc_instr_catalog",
            "Search available IEC 61131-3 standard FBs (TON/TOF/CTU/R_TRIG/...), MC_* motion control blocks, extension library, and CFC/FBD operators.",
            {
                {"type", "object"},
                {"properties", {
                    {"keyword", propStr("Optional case-insensitive filter on instruction/FB name.")},
                    {"category", propStr("Optional filter: 'all', 'iec', 'mc', 'ext', 'cfc' (default 'all').")},
                    {"include_signature", propBool("Include ST declaration signature for matched FBs (default true).")}
                }}
            },
            true
        },
        {
            "plc_graph_read",
            "Read a graphical POU (LD, FBD, SFC, or CFC) in compact AI-friendly JSON IR or export the project as PLCopen TC6 XML.",
            {
                {"type", "object"},
                {"properties", {
                    {"project_path", propStr("Optional .ldproj path.")},
                    {"pou_name", propStr("Graphical POU name (required unless format='plcopen_xml').")},
                    {"format", propStr("'compact_ir' (default), 'raw_json', or 'plcopen_xml'.")}
                }}
            },
            true
        },
        {
            "plc_graph_apply",
            "Create or update a graphical POU (LD, FBD, SFC, CFC) via structured JSON body or PLCopen XML import, and validate with ieccore compilers.",
            {
                {"type", "object"},
                {"properties", {
                    {"project_path", propStr("Optional .ldproj path.")},
                    {"pou_name", propStr("Target graphical POU name (ignored when plcopen_xml is provided).")},
                    {"language", propStr("Graphical language: 'ld', 'fbd', 'sfc', or 'cfc'.")},
                    {"kind", propStr("POU kind when creating: 'PROGRAM', 'FUNCTION_BLOCK', 'FUNCTION' (default 'PROGRAM').")},
                    {"body", {{"type", "object"}, {"description", "Graphical body JSON matching LadderApp LD/FBD/SFC/CFC schema."}}},
                    {"plcopen_xml", propStr("Optional PLCopen TC6 XML string to import into the project.")},
                    {"auto_check", propBool("Validate with ieccore/runtime compiler after applying (default true).")}
                }}
            },
            false
        },
        {
            "plc_diff_preview",
            "Preview a unified line diff between an existing POU's current text/JSON and proposed new content without modifying the project.",
            {
                {"type", "object"},
                {"properties", {
                    {"project_path", propStr("Optional .ldproj path.")},
                    {"pou_name", propStr("Existing POU name.")},
                    {"proposed_text", propStr("Proposed new text (for ST/IL) or JSON string (for graphical POUs).")}
                }},
                {"required", json::array({"pou_name", "proposed_text"})}
            },
            true
        },
        {
            "plc_compile_check",
            "Compile the full multi-language PLC project (ST/IL/LD/FBD/SFC/CFC + StLink + types) and return structured diagnostics.",
            {
                {"type", "object"},
                {"properties", {
                    {"project_path", propStr("Optional .ldproj path.")}
                }}
            },
            true
        },
        {
            "plc_run_selftest",
            "Run deterministic PLC simulation cycles in virtual/fake mode with optional per-cycle variable inputs and return watched variable values.",
            {
                {"type", "object"},
                {"properties", {
                    {"project_path", propStr("Optional .ldproj path.")},
                    {"cycles", propInt("Number of scan cycles to execute (default 20, max 10000).")},
                    {"inputs", {
                        {"type", "object"},
                        {"description", "Map of cycle index string -> { varName: value }, e.g. {\"0\": {\"pwrEn\": 1}, \"5\": {\"go\": 1}}."}
                    }},
                    {"watch", {
                        {"type", "array"},
                        {"description", "Optional list of variable names to return (empty = return all variables)."},
                        {"items", {{"type", "string"}}}
                    }},
                    {"sample_cycles", {
                        {"type", "array"},
                        {"description", "Optional list of 0-based cycle indices at which to capture intermediate variable snapshots."},
                        {"items", {{"type", "integer"}}}
                    }}
                }}
            },
            true
        }
    };
}

bool PlcToolEngine::ResolveProject(const json& args, ProjectDoc& loadedDoc,
                                   ProjectDoc*& docPtr, std::string& filePath,
                                   bool& isLive, std::string& err) const {
    const std::string reqPath = args.value("project_path", std::string());
    if (reqPath.empty() && host_.getLiveDoc) {
        ProjectDoc* live = host_.getLiveDoc();
        if (live != nullptr) {
            docPtr = live;
            filePath = host_.getProjectPath ? host_.getProjectPath() : defaultProjectPath_;
            isLive = true;
            return true;
        }
    }
    filePath = !reqPath.empty() ? reqPath
                                : (host_.getProjectPath && !host_.getProjectPath().empty()
                                       ? host_.getProjectPath()
                                       : defaultProjectPath_);
    if (filePath.empty()) {
        err = "No project_path specified and no active project loaded.";
        return false;
    }
    if (!ProjectDoc::LoadFromFile(filePath, loadedDoc, err)) {
        return false;
    }
    docPtr = &loadedDoc;
    isLive = false;
    return true;
}

bool PlcToolEngine::CommitProject(ProjectDoc* docPtr, const std::string& filePath,
                                  bool isLive, const std::string& pouName,
                                  const std::string& action, std::string& err) const {
    if (isLive) {
        if (host_.onDocMutated) {
            host_.onDocMutated(pouName, action);
        }
        return true;
    }
    if (filePath.empty()) {
        err = "Cannot save project: empty file path.";
        return false;
    }
    return docPtr->SaveToFile(filePath, err);
}

json PlcToolEngine::RunCompileCheckOnDoc(const ProjectDoc& doc, const std::string& includeDir) const {
    TempFileGuard tmpGuard(MakeTempLdprojPath());
    std::string saveErr;
    if (!doc.SaveToFile(tmpGuard.path, saveErr)) {
        return {{"ok", false}, {"error", "Failed to write temp project snapshot: " + saveErr}};
    }

    int rc = -1;
    std::ostringstream errCapture;
    {
        // 串行化全局 std::cerr 捕获，避免并发工具调用互相污染诊断流
        std::lock_guard<std::mutex> lock(CerrCaptureMutex());
        auto* oldBuf = std::cerr.rdbuf(errCapture.rdbuf());
        struct CerrRestorer {
            std::streambuf* buf;
            ~CerrRestorer() { std::cerr.rdbuf(buf); }
        } restorer{oldBuf};

        rt::RuntimeEngine engine;
        engine.SetFakeMode(true);
        rc = engine.LoadAndCompile(tmpGuard.path, includeDir, /*skipNetwork=*/true);
    }

    json diags = json::array();
    for (const auto& line : SplitLines(errCapture.str())) {
        if (!line.empty()) diags.push_back(line);
    }

    return {
        {"ok", rc == 0},
        {"return_code", rc},
        {"diagnostics", diags}
    };
}

json PlcToolEngine::Execute(const std::string& toolName, const json& args) {
    try {
        const json safeArgs = args.is_object() ? args : json::object();
        if (toolName == "plc_project_overview") return ToolProjectOverview(safeArgs);
        if (toolName == "plc_read_pou") return ToolReadPou(safeArgs);
        if (toolName == "plc_list_symbols") return ToolListSymbols(safeArgs);
        if (toolName == "plc_get_diagnostics") return ToolGetDiagnostics(safeArgs);
        if (toolName == "plc_write_pou_text") return ToolWritePouText(safeArgs);
        if (toolName == "plc_edit_vars") return ToolEditVars(safeArgs);
        if (toolName == "plc_rename_var") return ToolRenameVar(safeArgs);
        if (toolName == "plc_instr_catalog") return ToolInstrCatalog(safeArgs);
        if (toolName == "plc_graph_read") return ToolGraphRead(safeArgs);
        if (toolName == "plc_graph_apply") return ToolGraphApply(safeArgs);
        if (toolName == "plc_diff_preview") return ToolDiffPreview(safeArgs);
        if (toolName == "plc_compile_check") return ToolCompileCheck(safeArgs);
        if (toolName == "plc_run_selftest") return ToolRunSelftest(safeArgs);
        return {{"ok", false}, {"error", "Unknown PLC tool: " + toolName}};
    } catch (const std::exception& ex) {
        return {{"ok", false}, {"error", std::string("Exception in ") + toolName + ": " + ex.what()}};
    }
}

json PlcToolEngine::ToolProjectOverview(const json& args) {
    ProjectDoc loaded;
    ProjectDoc* doc = nullptr;
    std::string path, err;
    bool isLive = false;
    if (!ResolveProject(args, loaded, doc, path, isLive, err)) {
        return {{"ok", false}, {"error", err}};
    }

    json pous = json::array();
    for (const auto& p : doc->pous) {
        json pj = {
            {"name", p.name},
            {"kind", PouKindName(p.kind)},
            {"language", PouLangName(p.language)},
            {"vars_count", p.vars.size()},
            {"members_count", p.members.size()}
        };
        if (!p.group.empty()) pj["group"] = p.group;
        if (p.language == PouLanguage::St || p.language == PouLanguage::Il) {
            pj["lines"] = SplitLines(p.text).size();
        }
        pous.push_back(std::move(pj));
    }

    json axes = json::array();
    for (const auto& ax : doc->ethercat.axes) {
        axes.push_back({{"name", ax.name}, {"slave", ax.slave}, {"unit", ax.unit}, {"mode", ax.mode}});
    }

    json ioBits = json::array();
    for (const auto& b : doc->ethercat.ioBits) {
        ioBits.push_back({{"name", b.name}, {"dir", b.input ? "in" : "out"}, {"slave", b.slave}, {"idx", b.idx}});
    }

    json tasks = json::array();
    for (const auto& t : doc->tasks) {
        tasks.push_back({{"name", t.name}, {"intervalMs", t.intervalUs / 1000.0}, {"priority", t.priority}, {"programs", t.pous}});
    }

    json res = {
        {"ok", true},
        {"project_path", path},
        {"live_editor", isLive},
        {"format", doc->format},
        {"cycleUs", doc->ethercat.cycleUs},
        {"pous", pous},
        {"globals_count", doc->globals.size()},
        {"tasks", tasks},
        {"axes", axes},
        {"io_bits", ioBits},
        {"has_st_types", !doc->stTypes.empty()},
        {"has_config_text", !doc->configText.empty()}
    };
    if (host_.getActivePou) {
        res["active_pou"] = host_.getActivePou();
    }
    return res;
}

json PlcToolEngine::ToolReadPou(const json& args) {
    ProjectDoc loaded;
    ProjectDoc* doc = nullptr;
    std::string path, err;
    bool isLive = false;
    if (!ResolveProject(args, loaded, doc, path, isLive, err)) {
        return {{"ok", false}, {"error", err}};
    }

    const std::string name = args.value("pou_name", std::string());
    if (name == "__types__") {
        return {{"ok", true}, {"pou_name", "__types__"}, {"language", "st"}, {"text", doc->stTypes}};
    }
    if (name == "__config__") {
        return {{"ok", true}, {"pou_name", "__config__"}, {"language", "st"}, {"text", doc->configText}};
    }

    const PouDoc* pou = doc->FindPou(name);
    if (!pou) {
        return {{"ok", false}, {"error", "POU not found: " + name}};
    }

    json vars = json::array();
    for (const auto& v : pou->vars) vars.push_back(VarDeclToJson(v));

    json res = {
        {"ok", true},
        {"name", pou->name},
        {"kind", PouKindName(pou->kind)},
        {"language", PouLangName(pou->language)},
        {"vars", vars}
    };
    if (!pou->members.empty()) {
        json mems = json::array();
        for (const auto& m : pou->members) {
            json mj = {
                {"name", m.name},
                {"language", PouLangName(m.language)}
            };
            if (!m.text.empty()) mj["text"] = m.text;
            mems.push_back(std::move(mj));
        }
        res["members"] = std::move(mems);
    }

    const bool includeRaw = args.value("include_raw_json", true);
    switch (pou->language) {
        case PouLanguage::St:
        case PouLanguage::Il:
            res["text"] = pou->text;
            break;
        case PouLanguage::Ld:
            if (includeRaw) res["ladder"] = pou->ladder;
            break;
        case PouLanguage::Fbd:
            if (includeRaw) res["fbd"] = pou->fbd;
            break;
        case PouLanguage::Sfc:
            if (includeRaw) res["sfc"] = pou->sfc;
            break;
        case PouLanguage::Cfc:
            if (includeRaw) res["cfc"] = pou->cfc;
            break;
        case PouLanguage::Ir:
            res["ops_count"] = pou->ir.ops.size();
            break;
    }
    return res;
}

json PlcToolEngine::ToolListSymbols(const json& args) {
    ProjectDoc loaded;
    ProjectDoc* doc = nullptr;
    std::string path, err;
    bool isLive = false;
    if (!ResolveProject(args, loaded, doc, path, isLive, err)) {
        return {{"ok", false}, {"error", err}};
    }
    const std::string kw = args.value("keyword", std::string());

    json symbols = json::array();
    for (const auto& [name, type] : VisibleVarDecls(*doc)) {
        if (ContainsICase(name, kw) || ContainsICase(type, kw)) {
            symbols.push_back({{"name", name}, {"type", type}});
        }
    }

    json globals = json::array();
    for (const auto& g : doc->globals) {
        if (ContainsICase(g.name, kw) || ContainsICase(g.type, kw)) {
            globals.push_back(VarDeclToJson(g));
        }
    }

    return {
        {"ok", true},
        {"count", symbols.size()},
        {"symbols", symbols},
        {"globals", globals}
    };
}

json PlcToolEngine::ToolGetDiagnostics(const json& args) {
    if (args.value("project_path", std::string()).empty() && host_.onGetHostDiagnostics) {
        json hostDiags = host_.onGetHostDiagnostics();
        if (!hostDiags.is_null()) return hostDiags;
    }
    return ToolCompileCheck(args);
}

json PlcToolEngine::ToolWritePouText(const json& args) {
    ProjectDoc loaded;
    ProjectDoc* doc = nullptr;
    std::string path, err;
    bool isLive = false;
    if (!ResolveProject(args, loaded, doc, path, isLive, err)) {
        return {{"ok", false}, {"error", err}};
    }

    const std::string name = args.value("pou_name", std::string());
    const std::string newText = args.value("text", std::string());
    const bool autoCheck = args.value("auto_check", true);

    if (name.empty()) return {{"ok", false}, {"error", "pou_name is required."}};

    bool created = false;
    if (name == "__types__") {
        doc->stTypes = newText;
    } else if (name == "__config__") {
        doc->configText = newText;
    } else {
        PouDoc* pou = doc->FindPou(name);
        if (!pou) {
            PouDoc np;
            np.name = name;
            std::string langStr = args.value("language", std::string("st"));
            PouLanguage lang = PouLanguage::St;
            if (!PouLangFromName(langStr, lang) ||
                (lang != PouLanguage::St && lang != PouLanguage::Il)) {
                return {{"ok", false}, {"error", "language must be 'st' or 'il' for plc_write_pou_text."}};
            }
            np.language = lang;
            std::string kindStr = args.value("kind", std::string("PROGRAM"));
            PouKind kind = PouKind::Program;
            if (!PouKindFromName(kindStr, kind)) {
                return {{"ok", false}, {"error", "Invalid POU kind: " + kindStr}};
            }
            np.kind = kind;
            np.text = newText;
            doc->pous.push_back(std::move(np));
            created = true;
        } else {
            if (pou->language != PouLanguage::St && pou->language != PouLanguage::Il) {
                return {{"ok", false}, {"error", "POU '" + name + "' is graphical (" + PouLangName(pou->language) + "); use plc_graph_apply instead."}};
            }
            if (args.contains("start_line") && args.contains("end_line")) {
                int sLine = args["start_line"].get<int>();
                int eLine = args["end_line"].get<int>();
                auto lines = SplitLines(pou->text);
                if (sLine < 1 || eLine < sLine || static_cast<size_t>(sLine) > lines.size() + 1) {
                    return {{"ok", false}, {"error", "Invalid start_line/end_line range."}};
                }
                auto repl = SplitLines(newText);
                std::vector<std::string> merged;
                for (int i = 0; i < sLine - 1 && static_cast<size_t>(i) < lines.size(); ++i)
                    merged.push_back(lines[static_cast<size_t>(i)]);
                for (auto& r : repl) merged.push_back(std::move(r));
                for (size_t i = static_cast<size_t>(eLine); i < lines.size(); ++i)
                    merged.push_back(lines[i]);
                std::ostringstream oss;
                for (size_t i = 0; i < merged.size(); ++i) {
                    if (i > 0) oss << "\n";
                    oss << merged[i];
                }
                pou->text = oss.str();
            } else {
                pou->text = newText;
            }
        }
    }

    if (!CommitProject(doc, path, isLive, name, created ? "create_pou" : "write_pou_text", err)) {
        return {{"ok", false}, {"error", err}};
    }

    json res = {
        {"ok", true},
        {"pou_name", name},
        {"created", created}
    };
    if (autoCheck) {
        std::string incDir = path.empty() ? std::string() : fs::path(path).parent_path().string();
        res["compile_check"] = RunCompileCheckOnDoc(*doc, incDir);
    }
    return res;
}

json PlcToolEngine::ToolEditVars(const json& args) {
    ProjectDoc loaded;
    ProjectDoc* doc = nullptr;
    std::string path, err;
    bool isLive = false;
    if (!ResolveProject(args, loaded, doc, path, isLive, err)) {
        return {{"ok", false}, {"error", err}};
    }

    const std::string pouName = args.value("pou_name", std::string());
    const std::string action = args.value("action", std::string("upsert"));
    if (!args.contains("vars") || !args["vars"].is_array()) {
        return {{"ok", false}, {"error", "vars array is required."}};
    }

    std::vector<VarDecl>* target = nullptr;
    if (pouName == "__globals__") {
        target = &doc->globals;
    } else {
        PouDoc* p = doc->FindPou(pouName);
        if (!p) return {{"ok", false}, {"error", "POU not found: " + pouName}};
        target = &p->vars;
    }

    if (action == "replace_all") {
        target->clear();
        for (const auto& vj : args["vars"]) target->push_back(JsonToVarDecl(vj));
    } else if (action == "upsert") {
        for (const auto& vj : args["vars"]) {
            VarDecl nv = JsonToVarDecl(vj);
            if (nv.name.empty()) continue;
            auto it = std::find_if(target->begin(), target->end(), [&](const VarDecl& existing) {
                return ToLower(existing.name) == ToLower(nv.name);
            });
            if (it != target->end()) *it = nv;
            else target->push_back(nv);
        }
    } else if (action == "delete") {
        for (const auto& vj : args["vars"]) {
            std::string delName = vj.is_string() ? vj.get<std::string>() : vj.value("name", std::string());
            target->erase(std::remove_if(target->begin(), target->end(), [&](const VarDecl& existing) {
                return ToLower(existing.name) == ToLower(delName);
            }), target->end());
        }
    } else {
        return {{"ok", false}, {"error", "Invalid action: " + action}};
    }

    if (!CommitProject(doc, path, isLive, pouName, "edit_vars", err)) {
        return {{"ok", false}, {"error", err}};
    }
    return {{"ok", true}, {"pou_name", pouName}, {"vars_count", target->size()}};
}

json PlcToolEngine::ToolRenameVar(const json& args) {
    const std::string from = args.value("from", std::string());
    const std::string to = args.value("to", std::string());
    const std::string scopePou = args.value("scope_pou", std::string());
    if (from.empty() || to.empty()) {
        return {{"ok", false}, {"error", "'from' and 'to' are required."}};
    }

    if (args.value("project_path", std::string()).empty() && host_.onRenameVar) {
        std::string why;
        bool ok = host_.onRenameVar(from, to, scopePou, why);
        return {{"ok", ok}, {"from", from}, {"to", to}, {"message", why}};
    }

    ProjectDoc loaded;
    ProjectDoc* doc = nullptr;
    std::string path, err;
    bool isLive = false;
    if (!ResolveProject(args, loaded, doc, path, isLive, err)) {
        return {{"ok", false}, {"error", err}};
    }

    int replacements = 0;
    if (scopePou.empty()) {
        for (auto& g : doc->globals) {
            if (ToLower(g.name) == ToLower(from)) { g.name = to; ++replacements; }
        }
    }
    for (auto& p : doc->pous) {
        if (!scopePou.empty() && ToLower(p.name) != ToLower(scopePou)) continue;
        for (auto& v : p.vars) {
            if (ToLower(v.name) == ToLower(from)) { v.name = to; ++replacements; }
        }
        replacements += ReplaceIdentInText(p.text, from, to);
        replacements += ReplaceIdentInJsonStrings(p.ladder, from, to);
        replacements += ReplaceIdentInJsonStrings(p.fbd, from, to);
        replacements += ReplaceIdentInJsonStrings(p.sfc, from, to);
        replacements += ReplaceIdentInJsonStrings(p.cfc, from, to);
    }

    if (!CommitProject(doc, path, isLive, scopePou, "rename_var", err)) {
        return {{"ok", false}, {"error", err}};
    }
    return {{"ok", true}, {"from", from}, {"to", to}, {"replacements", replacements}};
}

json PlcToolEngine::ToolInstrCatalog(const json& args) {
    const std::string kw = args.value("keyword", std::string());
    const std::string cat = ToLower(args.value("category", std::string("all")));
    const bool incSig = args.value("include_signature", true);

    json items = json::array();
    auto appendLib = [&](const std::vector<PouDoc>& lib, const std::string& libTag) {
        for (const auto& p : lib) {
            if (!ContainsICase(p.name, kw)) continue;
            json item = {
                {"name", p.name},
                {"kind", PouKindName(p.kind)},
                {"category", libTag}
            };
            if (incSig) item["signature"] = ExtractHeaderSignature(p.text);
            items.push_back(std::move(item));
        }
    };

    if (cat == "all" || cat == "iec") appendLib(IecStandardLibrary(), "iec_standard");
    if (cat == "all" || cat == "mc") appendLib(McMotionLibrary(), "mc_motion");
    if (cat == "all" || cat == "ext") appendLib(IecExtensionLibrary(), "iec_extension");
    if (cat == "all" || cat == "cfc") {
        for (const auto& op : CfcOperatorTable()) {
            if (!ContainsICase(op.name, kw)) continue;
            items.push_back({
                {"name", op.name},
                {"category", "cfc_operator"},
                {"arity", op.arity},
                {"infix", op.infix},
                {"result_type", op.resultType}
            });
        }
    }

    return {{"ok", true}, {"count", items.size()}, {"items", items}};
}

json PlcToolEngine::ToolGraphRead(const json& args) {
    ProjectDoc loaded;
    ProjectDoc* doc = nullptr;
    std::string path, err;
    bool isLive = false;
    if (!ResolveProject(args, loaded, doc, path, isLive, err)) {
        return {{"ok", false}, {"error", err}};
    }

    const std::string fmt = args.value("format", std::string("compact_ir"));
    if (fmt == "plcopen_xml") {
        std::string xmlOut;
        PlcOpenResult poRes;
        std::string poErr;
        if (!ExportPlcOpenXml(*doc, fs::path(path).stem().string(), xmlOut, poRes, poErr)) {
            return {{"ok", false}, {"error", poErr}};
        }
        return {{"ok", true}, {"format", "plcopen_xml"}, {"xml", xmlOut}, {"warnings", poRes.warnings}};
    }

    const std::string pouName = args.value("pou_name", std::string());
    const PouDoc* pou = doc->FindPou(pouName);
    if (!pou) return {{"ok", false}, {"error", "POU not found: " + pouName}};

    json vars = json::array();
    for (const auto& v : pou->vars) vars.push_back(VarDeclToJson(v));

    json res = {
        {"ok", true},
        {"pou_name", pou->name},
        {"language", PouLangName(pou->language)},
        {"vars", vars}
    };

    const bool compact = (fmt != "raw_json");
    res["format"] = compact ? "compact_ir" : "raw_json";

    if (pou->language == PouLanguage::Ld) {
        res["body"] = compact ? StripUiLayoutFields(pou->ladder) : pou->ladder;
    } else if (pou->language == PouLanguage::Fbd) {
        res["body"] = compact ? StripUiLayoutFields(pou->fbd) : pou->fbd;
    } else if (pou->language == PouLanguage::Sfc) {
        res["body"] = compact ? StripUiLayoutFields(pou->sfc) : pou->sfc;
    } else if (pou->language == PouLanguage::Cfc) {
        res["body"] = compact ? StripUiLayoutFields(pou->cfc) : pou->cfc;
        // Also provide generated ST view when CFC compiles cleanly!
        CfcGraph g;
        std::string gErr;
        if (CfcFromJson(pou->cfc, g, gErr)) {
            CfcCompiler cc;
            auto cr = cc.Compile(pou->name, g);
            if (!cr.generatedSt.empty()) res["generated_st"] = cr.generatedSt;
        }
    } else {
        return {{"ok", false}, {"error", "POU is not graphical: " + pouName}};
    }
    return res;
}

json PlcToolEngine::ToolGraphApply(const json& args) {
    ProjectDoc loaded;
    ProjectDoc* doc = nullptr;
    std::string path, err;
    bool isLive = false;
    if (!ResolveProject(args, loaded, doc, path, isLive, err)) {
        return {{"ok", false}, {"error", err}};
    }

    const bool autoCheck = args.value("auto_check", true);

    // Path 1: PLCopen XML import
    if (args.contains("plcopen_xml") && args["plcopen_xml"].is_string()) {
        PlcOpenResult poRes;
        std::string poErr;
        if (!ImportPlcOpenXml(args["plcopen_xml"].get<std::string>(), *doc, poRes, poErr)) {
            return {{"ok", false}, {"error", poErr}};
        }
        if (!CommitProject(doc, path, isLive, "", "import_plcopen_xml", err)) {
            return {{"ok", false}, {"error", err}};
        }
        json res = {{"ok", true}, {"warnings", poRes.warnings}};
        if (autoCheck) {
            std::string incDir = path.empty() ? std::string() : fs::path(path).parent_path().string();
            res["compile_check"] = RunCompileCheckOnDoc(*doc, incDir);
        }
        return res;
    }

    // Path 2: Direct structured JSON graph body for LD / FBD / SFC / CFC
    const std::string pouName = args.value("pou_name", std::string());
    const std::string langStr = args.value("language", std::string());
    if (pouName.empty() || !args.contains("body") || !args["body"].is_object()) {
        return {{"ok", false}, {"error", "pou_name and body object are required."}};
    }

    PouLanguage lang = PouLanguage::Ld;
    if (!PouLangFromName(langStr, lang) ||
        (lang != PouLanguage::Ld && lang != PouLanguage::Fbd &&
         lang != PouLanguage::Sfc && lang != PouLanguage::Cfc)) {
        return {{"ok", false}, {"error", "language must be one of ld, fbd, sfc, cfc."}};
    }

    // Validate model schema before mutating ProjectDoc
    const json& body = args["body"];
    std::string parseErr;
    if (lang == PouLanguage::Ld) {
        const bool hasProgram = body.contains("Program") && body["Program"].is_array();
        const bool hasRungs = body.contains("rungs") && body["rungs"].is_array();
        if (!hasProgram && !hasRungs) {
            return {{"ok", false}, {"error", "Invalid LD JSON: expected 'Program' (or 'rungs') array."}};
        }
    } else if (lang == PouLanguage::Fbd) {
        FbdGraph g;
        if (!FbdFromJson(body, g, parseErr)) {
            return {{"ok", false}, {"error", "Invalid FBD graph JSON: " + parseErr}};
        }
    } else if (lang == PouLanguage::Sfc) {
        SfcChart c;
        if (!SfcFromJson(body, c, parseErr)) {
            return {{"ok", false}, {"error", "Invalid SFC chart JSON: " + parseErr}};
        }
    } else if (lang == PouLanguage::Cfc) {
        CfcGraph g;
        if (!CfcFromJson(body, g, parseErr)) {
            return {{"ok", false}, {"error", "Invalid CFC graph JSON: " + parseErr}};
        }
    }

    PouDoc* pou = doc->FindPou(pouName);
    bool created = false;
    if (!pou) {
        PouDoc np;
        np.name = pouName;
        np.language = lang;
        PouKind kind = PouKind::Program;
        PouKindFromName(args.value("kind", std::string("PROGRAM")), kind);
        np.kind = kind;
        doc->pous.push_back(std::move(np));
        pou = &doc->pous.back();
        created = true;
    } else if (pou->language != lang) {
        return {{"ok", false}, {"error", "Existing POU language mismatch: expected " + std::string(PouLangName(pou->language))}};
    }

    if (lang == PouLanguage::Ld) pou->ladder = body;
    else if (lang == PouLanguage::Fbd) pou->fbd = body;
    else if (lang == PouLanguage::Sfc) pou->sfc = body;
    else if (lang == PouLanguage::Cfc) pou->cfc = body;

    if (!CommitProject(doc, path, isLive, pouName, created ? "create_graph_pou" : "update_graph_pou", err)) {
        return {{"ok", false}, {"error", err}};
    }

    json res = {{"ok", true}, {"pou_name", pouName}, {"language", langStr}, {"created", created}};
    if (autoCheck) {
        std::string incDir = path.empty() ? std::string() : fs::path(path).parent_path().string();
        res["compile_check"] = RunCompileCheckOnDoc(*doc, incDir);
    }
    return res;
}

json PlcToolEngine::ToolDiffPreview(const json& args) {
    ProjectDoc loaded;
    ProjectDoc* doc = nullptr;
    std::string path, err;
    bool isLive = false;
    if (!ResolveProject(args, loaded, doc, path, isLive, err)) {
        return {{"ok", false}, {"error", err}};
    }

    const std::string pouName = args.value("pou_name", std::string());
    const std::string proposed = args.value("proposed_text", std::string());
    std::string current;
    if (pouName == "__types__") current = doc->stTypes;
    else if (pouName == "__config__") current = doc->configText;
    else {
        const PouDoc* p = doc->FindPou(pouName);
        if (!p) return {{"ok", false}, {"error", "POU not found: " + pouName}};
        if (p->language == PouLanguage::St || p->language == PouLanguage::Il) current = p->text;
        else if (p->language == PouLanguage::Ld) current = p->ladder.dump(2);
        else if (p->language == PouLanguage::Fbd) current = p->fbd.dump(2);
        else if (p->language == PouLanguage::Sfc) current = p->sfc.dump(2);
        else if (p->language == PouLanguage::Cfc) current = p->cfc.dump(2);
    }

    json diff = ComputeLineDiff(current, proposed);
    diff["ok"] = true;
    diff["pou_name"] = pouName;
    return diff;
}

json PlcToolEngine::ToolCompileCheck(const json& args) {
    ProjectDoc loaded;
    ProjectDoc* doc = nullptr;
    std::string path, err;
    bool isLive = false;
    if (!ResolveProject(args, loaded, doc, path, isLive, err)) {
        return {{"ok", false}, {"error", err}};
    }
    std::string incDir = path.empty() ? std::string() : fs::path(path).parent_path().string();
    return RunCompileCheckOnDoc(*doc, incDir);
}

json PlcToolEngine::ToolRunSelftest(const json& args) {
    ProjectDoc loaded;
    ProjectDoc* doc = nullptr;
    std::string path, err;
    bool isLive = false;
    if (!ResolveProject(args, loaded, doc, path, isLive, err)) {
        return {{"ok", false}, {"error", err}};
    }

    const int cycles = std::clamp(args.value("cycles", 20), 1, 10000);
    TempFileGuard tmpGuard(MakeTempLdprojPath());
    std::string saveErr;
    if (!doc->SaveToFile(tmpGuard.path, saveErr)) {
        return {{"ok", false}, {"error", "Failed to write temp snapshot: " + saveErr}};
    }

    rt::RuntimeEngine engine;
    engine.SetFakeMode(true);
    std::string incDir = path.empty() ? std::string() : fs::path(path).parent_path().string();
    int rc = -1;
    std::ostringstream errCapture;
    {
        std::lock_guard<std::mutex> lock(CerrCaptureMutex());
        auto* oldBuf = std::cerr.rdbuf(errCapture.rdbuf());
        struct CerrRestorer {
            std::streambuf* buf;
            ~CerrRestorer() { std::cerr.rdbuf(buf); }
        } restorer{oldBuf};
        rc = engine.LoadAndCompile(tmpGuard.path, incDir, /*skipNetwork=*/true);
    }

    if (rc != 0) {
        json diags = json::array();
        for (const auto& l : SplitLines(errCapture.str())) {
            if (!l.empty()) diags.push_back(l);
        }
        return {{"ok", false}, {"error", "Compile failed before simulation"}, {"return_code", rc}, {"diagnostics", diags}};
    }

    // Parse per-cycle inputs: { "0": {"pwrEn": 1}, ... }
    std::map<int, std::map<std::string, IrValue>> cycleInputs;
    if (args.contains("inputs") && args["inputs"].is_object()) {
        for (auto& [k, vObj] : args["inputs"].items()) {
            int cIdx = -1;
            try { cIdx = std::stoi(k); } catch (...) { continue; }
            if (!vObj.is_object()) continue;
            for (auto& [vName, vVal] : vObj.items()) {
                if (vVal.is_boolean()) cycleInputs[cIdx][vName] = IrValue(vVal.get<bool>() ? 1LL : 0LL);
                else if (vVal.is_number_integer()) cycleInputs[cIdx][vName] = IrValue(vVal.get<long long>());
                else if (vVal.is_number_float()) cycleInputs[cIdx][vName] = IrValue(vVal.get<double>());
                else if (vVal.is_string()) cycleInputs[cIdx][vName] = IrValue::FromStr(vVal.get<std::string>());
            }
        }
    }

    std::set<int> sampleCycles;
    if (args.contains("sample_cycles") && args["sample_cycles"].is_array()) {
        for (const auto& sc : args["sample_cycles"]) {
            if (sc.is_number_integer()) sampleCycles.insert(sc.get<int>());
        }
    }

    auto extractVars = [&](const std::map<std::string, long long>& snap) -> json {
        json outVars = json::object();
        if (args.contains("watch") && args["watch"].is_array() && !args["watch"].empty()) {
            for (const auto& w : args["watch"]) {
                if (!w.is_string()) continue;
                std::string wn = w.get<std::string>();
                auto it = snap.find(wn);
                if (it != snap.end()) outVars[wn] = it->second;
                else outVars[wn] = nullptr;
            }
        } else {
            for (const auto& [k, v] : snap) {
                if (!k.empty() && k[0] == '$') continue;  // skip internal compiler temps
                outVars[k] = v;
            }
        }
        return outVars;
    };

    json samples = json::object();
    const long long cycleUs = std::max(100LL, engine.BasePeriodUs());
    for (int c = 0; c < cycles; ++c) {
        auto it = cycleInputs.find(c);
        if (it != cycleInputs.end()) {
            engine.SetValues(it->second);
        }
        if (engine.TaskScheduled()) {
            engine.RunScheduledCycle(static_cast<long long>(c) * cycleUs);
        } else {
            engine.SingleCycle();
        }
        if (sampleCycles.count(c) > 0) {
            samples[std::to_string(c)] = extractVars(engine.VarsSnapshot());
        }
    }

    json res = {
        {"ok", true},
        {"cycles_executed", cycles},
        {"cycle_us", cycleUs},
        {"vars", extractVars(engine.VarsSnapshot())}
    };
    if (!samples.empty()) {
        res["samples"] = std::move(samples);
    }
    return res;
}

std::string PlcToolEngine::BuildSystemPrompt() const {
    std::ostringstream oss;
    oss << "## LadderApp PLC AI Assistant Context\n"
        << "You have direct access to LadderApp's IEC 61131-3 PLC tools (`plc_*`) covering ST, IL, LD, FBD, SFC, and CFC.\n"
        << "Recommended workflow:\n"
        << "1. Inspect the project with `plc_project_overview`, `plc_read_pou`, and `plc_list_symbols` before editing.\n"
        << "2. Use `plc_instr_catalog` to verify exact IEC / MC_* motion FB parameter names.\n"
        << "3. For ST/IL edits, use `plc_write_pou_text` (auto_check=true) and fix any returned compiler diagnostics.\n"
        << "4. For graphical POUs (LD/FBD/SFC/CFC), inspect with `plc_graph_read`, edit via `plc_graph_apply`, and verify.\n"
        << "5. Verify runtime behavior with `plc_run_selftest` using deterministic cycle inputs.\n";

    if (host_.getLiveDoc) {
        if (const ProjectDoc* doc = host_.getLiveDoc()) {
            oss << "\n### Active Live Project Snapshot\n";
            if (host_.getProjectPath && !host_.getProjectPath().empty())
                oss << "- Project: `" << host_.getProjectPath() << "`\n";
            if (host_.getActivePou && !host_.getActivePou().empty())
                oss << "- Active POU: `" << host_.getActivePou() << "`\n";
            oss << "- POUs (" << doc->pous.size() << "): ";
            for (size_t i = 0; i < doc->pous.size(); ++i) {
                if (i > 0) oss << ", ";
                oss << doc->pous[i].name << "(" << PouLangName(doc->pous[i].language) << ")";
            }
            oss << "\n";
            if (!doc->ethercat.axes.empty()) {
                oss << "- EtherCAT Axes: ";
                for (size_t i = 0; i < doc->ethercat.axes.size(); ++i) {
                    if (i > 0) oss << ", ";
                    oss << doc->ethercat.axes[i].name << "[" << doc->ethercat.axes[i].unit << "]";
                }
                oss << "\n";
            }
        }
    }
    return oss.str();
}

}  // namespace plctools
}  // namespace ladderapp
