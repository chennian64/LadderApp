// ladderMcp：LadderApp PLC 工具标准 stdio MCP Server（JSON-RPC 2.0）。
// 供 MVisionAIAgent / Claude Code / Cursor / Gemini CLI 等任意外部 Agent 接入调用。
//
// 用法：
//   ladderMcp [--project <默认工程.ldproj>]
//
// 协议兼容：
//   - 同时支持标准 MCP 换行分隔 JSON-RPC（NDJSON）与 LSP 风格 Content-Length 帧头。
//   - 支持方法：initialize, notifications/initialized, ping, tools/list, tools/call。

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>

#include <nlohmann/json.hpp>
#include "ladderapp/plctools/PlcToolEngine.hpp"

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

using json = nlohmann::json;
using namespace ladderapp::plctools;

namespace {

// Read one JSON-RPC message from stdin (supports both newline-delimited JSON and Content-Length framing).
bool ReadMessage(std::istream& in, std::string& outPayload, bool& usedContentLength) {
    usedContentLength = false;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        // Check Content-Length header
        std::string lower = line;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (lower.rfind("content-length:", 0) == 0) {
            usedContentLength = true;
            size_t len = 0;
            try {
                len = std::stoull(line.substr(15));
            } catch (...) {
                return false;
            }
            // Skip remaining headers until empty line
            while (std::getline(in, line)) {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.empty()) break;
            }
            outPayload.resize(len);
            in.read(outPayload.data(), static_cast<std::streamsize>(len));
            return in.gcount() == static_cast<std::streamsize>(len);
        }

        // Plain NDJSON line
        outPayload = line;
        return true;
    }
    return false;
}

void WriteMessage(FILE* out, const json& msg, bool useContentLength) {
    const std::string body = msg.dump();
    if (useContentLength) {
        std::fprintf(out, "Content-Length: %zu\r\n\r\n", body.size());
        std::fwrite(body.data(), 1, body.size(), out);
    } else {
        std::fwrite(body.data(), 1, body.size(), out);
        std::fputc('\n', out);
    }
    std::fflush(out);
}

}  // namespace

int main(int argc, char* argv[]) {
    // 隔离 stdio MCP 协议通道：复制原始 stdout 专供 JSON-RPC 帧输出，
    // 将进程 fd 1 重定向到 stderr，防止 RuntimeEngine 等底层 printf 日志污染 MCP 帧流。
    FILE* mcpOut = stdout;
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
    int savedOutFd = _dup(_fileno(stdout));
    if (savedOutFd >= 0) {
        _dup2(_fileno(stderr), _fileno(stdout));
        if (FILE* f = _fdopen(savedOutFd, "wb")) {
            mcpOut = f;
        }
    }
#else
    int savedOutFd = dup(fileno(stdout));
    if (savedOutFd >= 0) {
        dup2(fileno(stderr), fileno(stdout));
        if (FILE* f = fdopen(savedOutFd, "wb")) {
            mcpOut = f;
        }
    }
#endif
    std::string defaultProject;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if ((a == "--project" || a == "-p") && i + 1 < argc) {
            defaultProject = argv[++i];
        }
    }

    PlcToolEngine engine(defaultProject);

    std::string payload;
    bool framed = false;
    while (ReadMessage(std::cin, payload, framed)) {
        json req;
        try {
            req = json::parse(payload);
        } catch (const std::exception& ex) {
            json err = {
                {"jsonrpc", "2.0"},
                {"id", nullptr},
                {"error", {{"code", -32700}, {"message", std::string("Parse error: ") + ex.what()}}}
            };
            WriteMessage(mcpOut, err, framed);
            continue;
        }

        const std::string method = req.value("method", std::string());
        const bool hasId = req.contains("id") && !req["id"].is_null();
        const json id = hasId ? req["id"] : json(nullptr);

        // Notifications have no id -> do not reply
        if (!hasId) {
            continue;
        }

        if (method == "initialize") {
            std::string clientProto = "2024-11-05";
            if (req.contains("params") && req["params"].is_object()) {
                clientProto = req["params"].value("protocolVersion", clientProto);
            }
            json resp = {
                {"jsonrpc", "2.0"},
                {"id", id},
                {"result", {
                    {"protocolVersion", clientProto},
                    {"capabilities", {
                        {"tools", {{"listChanged", false}}}
                    }},
                    {"serverInfo", {
                        {"name", "ladderapp-plc-mcp"},
                        {"version", "1.0.0"}
                    }},
                    {"instructions", engine.BuildSystemPrompt()}
                }}
            };
            WriteMessage(mcpOut, resp, framed);
        } else if (method == "ping") {
            WriteMessage(mcpOut, {{"jsonrpc", "2.0"}, {"id", id}, {"result", json::object()}}, framed);
        } else if (method == "tools/list") {
            json tools = json::array();
            for (const auto& t : PlcToolEngine::ToolDefinitions()) {
                tools.push_back({
                    {"name", t.name},
                    {"description", t.description},
                    {"inputSchema", t.inputSchema},
                    {"annotations", {
                        {"readOnlyHint", t.readOnly},
                        {"destructiveHint", !t.readOnly},
                        {"idempotentHint", t.readOnly},
                        {"openWorldHint", false}
                    }}
                });
            }
            WriteMessage(mcpOut, {
                {"jsonrpc", "2.0"},
                {"id", id},
                {"result", {{"tools", tools}}}
            }, framed);
        } else if (method == "tools/call") {
            if (!req.contains("params") || !req["params"].is_object()) {
                WriteMessage(mcpOut, {
                    {"jsonrpc", "2.0"},
                    {"id", id},
                    {"error", {{"code", -32602}, {"message", "Invalid params: object expected"}}}
                }, framed);
                continue;
            }
            const json& params = req["params"];
            const std::string toolName = params.value("name", std::string());
            if (toolName.empty()) {
                WriteMessage(mcpOut, {
                    {"jsonrpc", "2.0"},
                    {"id", id},
                    {"error", {{"code", -32602}, {"message", "Invalid params: missing tool name"}}}
                }, framed);
                continue;
            }
            const json toolArgs = params.contains("arguments") && params["arguments"].is_object()
                ? params["arguments"]
                : json::object();
            json toolResult = engine.Execute(toolName, toolArgs);
            const bool isError = !toolResult.value("ok", false);
            WriteMessage(mcpOut, {
                {"jsonrpc", "2.0"},
                {"id", id},
                {"result", {
                    {"content", json::array({
                        {{"type", "text"}, {"text", toolResult.dump(2)}}
                    })},
                    {"isError", isError}
                }}
            }, framed);
        } else {
            WriteMessage(mcpOut, {
                {"jsonrpc", "2.0"},
                {"id", id},
                {"error", {{"code", -32601}, {"message", "Method not found: " + method}}}
            }, framed);
        }
    }
    return 0;
}
