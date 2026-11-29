#pragma once
// plctools 模块：PLC AI 工具引擎核心（纯 C++17，无 Qt 依赖）。
// 同一套工具定义、执行逻辑与系统提示词同时服务于：
//   1) ladderEditor 进程内嵌入式 AI 面板（通过 PlcHostCallbacks 直连内存态 ProjectDoc）
//   2) ladderCli 独立命令行工具（供脚本或终端调用）
//   3) ladderMcp 独立 stdio MCP Server（JSON-RPC 2.0，供任意外部 Agent 调用）

#include <functional>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

#include "ladderapp/common/ProjectDoc.hpp"

namespace ladderapp {
namespace plctools {

struct PlcToolDef {
    std::string name;
    std::string description;
    nlohmann::json inputSchema;
    bool readOnly = false;
};

// 宿主回调：在 ladderEditor 进程内运行时注入；CLI/MCP 离线模式下均为空（直接操作 .ldproj 文件）。
struct PlcHostCallbacks {
    std::function<ProjectDoc*()> getLiveDoc;
    std::function<std::string()> getProjectPath;
    std::function<std::string()> getActivePou;
    std::function<void(const std::string& pouName, const std::string& action)> onDocMutated;
    std::function<bool(const std::string& from, const std::string& to,
                       const std::string& scopePou, std::string& why)> onRenameVar;
    std::function<nlohmann::json()> onGetHostDiagnostics;
};

class PlcToolEngine {
public:
    PlcToolEngine() = default;
    explicit PlcToolEngine(std::string defaultProjectPath);

    void SetDefaultProjectPath(const std::string& path) { defaultProjectPath_ = path; }
    const std::string& DefaultProjectPath() const { return defaultProjectPath_; }

    void SetHostCallbacks(PlcHostCallbacks cb) { host_ = std::move(cb); }

    // 全部 13 个 PLC 工具的 JSON Schema 定义
    static std::vector<PlcToolDef> ToolDefinitions();

    // 统一执行入口：返回 { "ok": bool, ... }，永不抛未捕获异常
    nlohmann::json Execute(const std::string& toolName, const nlohmann::json& args);

    // 领域系统提示词（对标 MVisionFlow 的 FlowBuildPromptProvider）
    std::string BuildSystemPrompt() const;

private:
    bool ResolveProject(const nlohmann::json& args, ProjectDoc& loadedDoc,
                        ProjectDoc*& docPtr, std::string& filePath,
                        bool& isLive, std::string& err) const;
    bool CommitProject(ProjectDoc* docPtr, const std::string& filePath,
                       bool isLive, const std::string& pouName,
                       const std::string& action, std::string& err) const;

    nlohmann::json ToolProjectOverview(const nlohmann::json& args);
    nlohmann::json ToolReadPou(const nlohmann::json& args);
    nlohmann::json ToolListSymbols(const nlohmann::json& args);
    nlohmann::json ToolGetDiagnostics(const nlohmann::json& args);
    nlohmann::json ToolWritePouText(const nlohmann::json& args);
    nlohmann::json ToolEditVars(const nlohmann::json& args);
    nlohmann::json ToolRenameVar(const nlohmann::json& args);
    nlohmann::json ToolInstrCatalog(const nlohmann::json& args);
    nlohmann::json ToolGraphRead(const nlohmann::json& args);
    nlohmann::json ToolGraphApply(const nlohmann::json& args);
    nlohmann::json ToolDiffPreview(const nlohmann::json& args);
    nlohmann::json ToolCompileCheck(const nlohmann::json& args);
    nlohmann::json ToolRunSelftest(const nlohmann::json& args);

    // 内部编译检查：落盘临时文件并调 RuntimeEngine::LoadAndCompile(skipNetwork=true)
    nlohmann::json RunCompileCheckOnDoc(const ProjectDoc& doc, const std::string& includeDir) const;

    std::string defaultProjectPath_;
    PlcHostCallbacks host_;
};

}  // namespace plctools
}  // namespace ladderapp
