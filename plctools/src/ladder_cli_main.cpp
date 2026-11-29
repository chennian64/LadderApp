// ladderCli：LadderApp PLC 工具命令行入口（与进程内 AI 面板、ladderMcp 共用 PlcToolEngine）。
//
// 用法：
//   ladderCli list-tools
//   ladderCli call <tool_name> [--project <file.ldproj>] [--args '<json>'] [--args-file <path>]
//   ladderCli overview <file.ldproj>
//   ladderCli read-pou <file.ldproj> <pou_name>
//   ladderCli compile <file.ldproj>
//   ladderCli selftest <file.ldproj> [--cycles N] [--inputs '<json>'] [--watch a,b]
//   ladderCli catalog [--keyword kw] [--category all|iec|mc|ext|cfc]

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>
#include "ladderapp/plctools/PlcToolEngine.hpp"

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

using json = nlohmann::json;
using namespace ladderapp::plctools;

namespace {

void PrintUsage() {
    std::cerr
        << "Usage:\n"
        << "  ladderCli [--compact] list-tools\n"
        << "  ladderCli [--compact] call <tool_name> [--project <file.ldproj>] [--args '<json>'] [--args-file <file|->]\n"
        << "  ladderCli [--compact] overview <file.ldproj>\n"
        << "  ladderCli [--compact] read-pou <file.ldproj> <pou_name>\n"
        << "  ladderCli [--compact] compile <file.ldproj>\n"
        << "  ladderCli [--compact] selftest <file.ldproj> [--cycles N] [--inputs '<json>'] [--watch v1,v2]\n"
        << "  ladderCli [--compact] catalog [--keyword kw] [--category all|iec|mc|ext|cfc]\n";
}

bool ReadAllText(const std::string& path, std::string& out, std::string& err) {
    if (path == "-") {
        std::ostringstream oss;
        oss << std::cin.rdbuf();
        out = oss.str();
        return true;
    }
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        err = "Failed to open args file: " + path;
        return false;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    out = oss.str();
    return true;
}

void PrintJson(FILE* out, const json& j, bool compact) {
    const std::string s = compact ? j.dump() : j.dump(2);
    std::fwrite(s.data(), 1, s.size(), out);
    std::fputc('\n', out);
    std::fflush(out);
}

}  // namespace

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    // 隔离 CLI 的 JSON stdout 输出：把底层 RuntimeEngine 等日志重定向到 stderr，
    // 确保 `ladderCli ... | jq` 等管道调用拿到纯净 JSON。
    FILE* cliOut = stdout;
#ifdef _WIN32
    int savedOutFd = _dup(_fileno(stdout));
    if (savedOutFd >= 0) {
        _dup2(_fileno(stderr), _fileno(stdout));
        if (FILE* f = _fdopen(savedOutFd, "wb")) {
            cliOut = f;
        }
    }
#else
    int savedOutFd = dup(fileno(stdout));
    if (savedOutFd >= 0) {
        dup2(fileno(stderr), fileno(stdout));
        if (FILE* f = fdopen(savedOutFd, "wb")) {
            cliOut = f;
        }
    }
#endif
    bool compact = false;
    std::vector<std::string> posArgs;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--compact") {
            compact = true;
            continue;
        }
        posArgs.push_back(std::move(a));
    }
    if (posArgs.empty()) {
        PrintUsage();
        return 1;
    }

    const std::string cmd = posArgs[0];
    if (cmd == "-h" || cmd == "--help" || cmd == "help") {
        PrintUsage();
        return 0;
    }

    try {
        PlcToolEngine engine;

        if (cmd == "list-tools" || cmd == "--list-tools") {
            json arr = json::array();
            for (const auto& t : PlcToolEngine::ToolDefinitions()) {
                arr.push_back({
                    {"name", t.name},
                    {"description", t.description},
                    {"readOnly", t.readOnly},
                    {"inputSchema", t.inputSchema}
                });
            }
            PrintJson(cliOut, arr, compact);
            return 0;
        }

        if (cmd == "call") {
            if (posArgs.size() < 2) {
                PrintUsage();
                return 1;
            }
            const std::string toolName = posArgs[1];
            json args = json::object();
            std::string projectPath;
            for (size_t i = 2; i < posArgs.size(); ++i) {
                const std::string& a = posArgs[i];
                if (a == "--project" && i + 1 < posArgs.size()) {
                    projectPath = posArgs[++i];
                } else if (a == "--args" && i + 1 < posArgs.size()) {
                    args = json::parse(posArgs[++i]);
                } else if (a == "--args-file" && i + 1 < posArgs.size()) {
                    std::string raw, readErr;
                    if (!ReadAllText(posArgs[++i], raw, readErr)) {
                        PrintJson(cliOut, {{"ok", false}, {"error", readErr}}, compact);
                        return 1;
                    }
                    args = json::parse(raw);
                }
            }
            if (!args.is_object()) {
                PrintJson(cliOut, {{"ok", false}, {"error", "--args / --args-file must be a JSON object."}}, compact);
                return 1;
            }
            if (!projectPath.empty()) {
                engine.SetDefaultProjectPath(projectPath);
                if (!args.contains("project_path")) args["project_path"] = projectPath;
            }
            json res = engine.Execute(toolName, args);
            PrintJson(cliOut, res, compact);
            return res.value("ok", false) ? 0 : 1;
        }

        if (cmd == "overview" && posArgs.size() >= 2) {
            json res = engine.Execute("plc_project_overview", {{"project_path", posArgs[1]}});
            PrintJson(cliOut, res, compact);
            return res.value("ok", false) ? 0 : 1;
        }

        if (cmd == "read-pou" && posArgs.size() >= 3) {
            json res = engine.Execute("plc_read_pou", {{"project_path", posArgs[1]}, {"pou_name", posArgs[2]}});
            PrintJson(cliOut, res, compact);
            return res.value("ok", false) ? 0 : 1;
        }

        if (cmd == "compile" && posArgs.size() >= 2) {
            json res = engine.Execute("plc_compile_check", {{"project_path", posArgs[1]}});
            PrintJson(cliOut, res, compact);
            return res.value("ok", false) ? 0 : 1;
        }

        if (cmd == "selftest" && posArgs.size() >= 2) {
            json args = {{"project_path", posArgs[1]}};
            for (size_t i = 2; i < posArgs.size(); ++i) {
                const std::string& a = posArgs[i];
                if (a == "--cycles" && i + 1 < posArgs.size()) args["cycles"] = std::stoi(posArgs[++i]);
                else if (a == "--inputs" && i + 1 < posArgs.size()) args["inputs"] = json::parse(posArgs[++i]);
                else if (a == "--watch" && i + 1 < posArgs.size()) {
                    json w = json::array();
                    std::stringstream ss(posArgs[++i]);
                    std::string item;
                    while (std::getline(ss, item, ',')) {
                        if (!item.empty()) w.push_back(item);
                    }
                    args["watch"] = w;
                }
            }
            json res = engine.Execute("plc_run_selftest", args);
            PrintJson(cliOut, res, compact);
            return res.value("ok", false) ? 0 : 1;
        }

        if (cmd == "catalog") {
            json args = json::object();
            for (size_t i = 1; i < posArgs.size(); ++i) {
                const std::string& a = posArgs[i];
                if (a == "--keyword" && i + 1 < posArgs.size()) args["keyword"] = posArgs[++i];
                else if (a == "--category" && i + 1 < posArgs.size()) args["category"] = posArgs[++i];
            }
            json res = engine.Execute("plc_instr_catalog", args);
            PrintJson(cliOut, res, compact);
            return res.value("ok", false) ? 0 : 1;
        }

        PrintUsage();
        return 1;
    } catch (const std::exception& ex) {
        PrintJson(cliOut, {{"ok", false}, {"error", std::string("CLI argument error: ") + ex.what()}}, compact);
        return 1;
    }
}
