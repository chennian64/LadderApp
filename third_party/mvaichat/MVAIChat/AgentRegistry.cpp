#include "AgentRegistry.h"
#include "EmbeddedSearchBranch.h"
#include <QCoreApplication>
#include <QFile>
#include <QRegularExpression>
#include <QSet>
#include <QDebug>

// ═══════════════════════════════════════════════════════════
// 双机制 Prompt 加载（与 AIChatDialog::loadAgentPrompt 一致）
// ═══════════════════════════════════════════════════════════

void AgentRegistry::loadPromptFromFile(const QString& name, const QString& prefix, QString& outPrompt)
{
    // 1. 尝试外部文件（<appdir>/prompts/ 目录覆盖）
    QString externalPath = QCoreApplication::applicationDirPath()
        + QStringLiteral("/prompts/") + prefix + name + QStringLiteral(".txt");
    QFile extFile(externalPath);
    if (extFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        outPrompt = QString::fromUtf8(extFile.readAll());
        extFile.close();
        return;
    }
    // 2. 回退到 qrc（prefix="/" + file="prompts/xxx.txt" → :/prompts/xxx.txt）
    //    qrc 格式：<qresource prefix="/"><file>prompts/xxx.txt</file>
    //    → 实际路径 /prompts/xxx.txt，与外部文件路径一致
    QFile resFile(QStringLiteral(":/prompts/") + prefix + name + QStringLiteral(".txt"));
    if (resFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        outPrompt = QString::fromUtf8(resFile.readAll());
        resFile.close();
        return;
    }
    // 3. 找不到则留空
    outPrompt.clear();
}

QString AgentRegistry::loadSystemPrompt(const QString& name)
{
    QString prompt;
    loadPromptFromFile(name, QStringLiteral("system_"), prompt);
    return prompt;
}

void AgentRegistry::loadAllSystemPrompts()
{
    _sysToolInstructions           = loadSystemPrompt(QStringLiteral("tool_instructions"));
    _sysToolInstructionsEditor     = loadSystemPrompt(QStringLiteral("tool_instructions_editor"));
    _sysSubagentInstructions       = loadSystemPrompt(QStringLiteral("subagent_instructions"));
    _sysSubagentInstructionsEditor = loadSystemPrompt(QStringLiteral("subagent_instructions_editor"));
    _sysOutputFormatting           = loadSystemPrompt(QStringLiteral("output_formatting"));
    _sysOutputFormattingEditor     = loadSystemPrompt(QStringLiteral("output_formatting_editor"));
    _sysGptAgentInstructions       = loadSystemPrompt(QStringLiteral("gpt_agent_instructions"));
    _sysGptAgentInstructionsSimple = loadSystemPrompt(QStringLiteral("gpt_agent_instructions_simple"));
    _sysLangJavaScript             = loadSystemPrompt(QStringLiteral("lang_javascript"));
    _sysLangCSharp                 = loadSystemPrompt(QStringLiteral("lang_csharp"));
    _sysLangExpression             = loadSystemPrompt(QStringLiteral("lang_expression"));
    _sysCompactionPrompt           = loadSystemPrompt(QStringLiteral("compaction_prompt"));
    _sysSpecStep1                  = loadSystemPrompt(QStringLiteral("spec_step1"));
    _sysSpecStep2                  = loadSystemPrompt(QStringLiteral("spec_step2"));
    _sysSpecStep3                  = loadSystemPrompt(QStringLiteral("spec_step3"));
    _sysSpecStep4                  = loadSystemPrompt(QStringLiteral("spec_step4"));
    _sysGoalPrompt                 = loadSystemPrompt(QStringLiteral("goal"));
    _sysGoalClarifyPrompt          = loadSystemPrompt(QStringLiteral("goal_clarify"));
    _sysWechatRule                 = loadSystemPrompt(QStringLiteral("wechat_rule"));
    _sysPonytailPrompt             = loadSystemPrompt(QStringLiteral("ponytail"));
}

// ...（保留现有 getter 方法）...

QString AgentRegistry::systemGptAgentInstructions(bool simpleMode) const
{
    return simpleMode && !_sysGptAgentInstructionsSimple.isEmpty()
        ? _sysGptAgentInstructionsSimple : _sysGptAgentInstructions;
}

QString AgentRegistry::systemLangContext(const QString& lang) const
{
    if (lang == QStringLiteral("JavaScript")) return _sysLangJavaScript;
    if (lang == QStringLiteral("CSharp"))     return _sysLangCSharp;
    return _sysLangExpression; // default
}

QString AgentRegistry::systemSpecStep(int step) const
{
    switch (step) {
    case 1:  return _sysSpecStep1;
    case 2:  return _sysSpecStep2;
    case 3:  return _sysSpecStep3;
    case 4:  return _sysSpecStep4;
    default: return {};
    }
}

QString AgentRegistry::systemToolInstructions(bool editorMode) const
{
    return editorMode && !_sysToolInstructionsEditor.isEmpty()
        ? _sysToolInstructionsEditor : _sysToolInstructions;
}

QString AgentRegistry::systemSubagentInstructions(bool editorMode) const
{
    return editorMode && !_sysSubagentInstructionsEditor.isEmpty()
        ? _sysSubagentInstructionsEditor : _sysSubagentInstructions;
}

QString AgentRegistry::systemOutputFormatting(bool editorMode) const
{
    return editorMode && !_sysOutputFormattingEditor.isEmpty()
        ? _sysOutputFormattingEditor : _sysOutputFormatting;
}

// ═══════════════════════════════════════════════════════════
// Agent 初始化（双机制加载 prompt）
// ═══════════════════════════════════════════════════════════

AgentRegistry::AgentRegistry(QObject* parent) : QObject(parent)
{
    loadAllSystemPrompts();
}

void AgentRegistry::initAgents()
{
    _agents.clear();

    auto addAgent = [&](const QString& name, const QString& desc,
                        const QString& mode, const QString& role,
                        bool canEdit, bool canBash, bool isAgentic,
                        const QStringList& parents) {
        QString prompt;
        loadPromptFromFile(name, QStringLiteral("agent_"), prompt);
        _agents.append({name, desc, mode, role,
                        canEdit, canBash, isAgentic,
                        prompt, parents, {}});
    };

    addAgent(QStringLiteral("build"),
             QObject::tr("Build - execute tools, edit files, run commands"),
             QStringLiteral("primary"), QStringLiteral("primary"),
             true, true, true, {});

    addAgent(QStringLiteral("plan"),
             QObject::tr("Plan - read-only analysis, produces plan file, then switches to build for execution"),
             QStringLiteral("primary"), QStringLiteral("primary"),
             false, false, true, {});

    addAgent(QStringLiteral("explore"),
             QObject::tr("Explore - Fast agent specialized for exploring codebases and flow scene nodes."),
             QStringLiteral("subagent"), QStringLiteral("subagent"),
             false, false, false,
             {QStringLiteral("build"), QStringLiteral("plan")});

    addAgent(QStringLiteral("general"),
             QObject::tr("General - General-purpose agent for researching complex questions and executing multi-step tasks."),
             QStringLiteral("subagent"), QStringLiteral("subagent"),
             true, true, true,
             {QStringLiteral("build"), QStringLiteral("plan")});

    addAgent(QStringLiteral("scout"),
             QObject::tr("Scout - Documentation and dependency source research specialist."),
             QStringLiteral("subagent"), QStringLiteral("subagent"),
             false, false, false,
             {QStringLiteral("build"), QStringLiteral("plan")});

    addAgent(QStringLiteral("spec-writer"),
             QObject::tr("Spec - Generate spec.md requirements document from description"),
             QStringLiteral("subagent"), QStringLiteral("subagent"),
             true, true, true,
             {QStringLiteral("build"), QStringLiteral("plan")});

    addAgent(QStringLiteral("designer"),
             QObject::tr("Design - Generate design.md design document from spec.md"),
             QStringLiteral("subagent"), QStringLiteral("subagent"),
             true, true, true,
             {QStringLiteral("build"), QStringLiteral("plan")});

    addAgent(QStringLiteral("task-planner"),
             QObject::tr("Task - Break down design.md into executable task list"),
             QStringLiteral("subagent"), QStringLiteral("subagent"),
             true, true, true,
             {QStringLiteral("build"), QStringLiteral("plan")});

    // Goal 模式独立评估器：非可对话子代理，仅作为「模型槽位」出现在模型配置中。
    // role="evaluator" 使其被排除在 @ 提及、task 工具枚举、主代理选择器之外，
    // 只在模型配置的 Agent 模型区显示，供用户为目标完成度评估指定独立（小）模型。
    // 不加载 prompt 文件、不参与工具过滤、无 parentAgents。
    addAgent(QStringLiteral("goal-evaluator"),
             QObject::tr("Goal Evaluator - independent model that judges goal completion each turn (leave unset to use self-report markers)"),
             QStringLiteral("evaluator"), QStringLiteral("evaluator"),
             false, false, false, {});

    _currentAgent = QStringLiteral("build");
}

// ═══════════════════════════════════════════════════════════
// Agent 查询
// ═══════════════════════════════════════════════════════════

void AgentRegistry::setCurrentAgent(const QString& name)
{
    // 空名 = 「这一层没有覆盖」（会话快照留空 / 全局配置里的脏数据），不是「未知代理」：
    // 保持当前值返回即可。若照旧走下面的 warning 分支，启动链路
    // （AIChatDialog::loadAiConfig、编辑器 AI 面板初始化）每次都会打一行
    // `unknown agent: ""`，把真正的 "查不到的技能集" 告警淹掉。
    if (name.isEmpty())
        return;
    if (_currentAgent == name) return;
    if (!findAgent(name)) {
        qWarning() << "[AgentRegistry] unknown agent:" << name;
        return;
    }
    _currentAgent = name;
    Q_EMIT currentAgentChanged(name);
}

const AgentDef* AgentRegistry::findAgent(const QString& name) const
{
    for (const auto& a : _agents)
        if (a.name == name) return &a;
    return nullptr;
}

const AgentDef* AgentRegistry::currentAgentDef() const
{
    return findAgent(_currentAgent);
}

QStringList AgentRegistry::availableAgentNames() const
{
    QStringList names;
    for (const auto& a : _agents)
        names.append(a.name);
    return names;
}

bool AgentRegistry::hasAgent(const QString& name) const
{
    return findAgent(name) != nullptr;
}

void AgentRegistry::setAgentModelName(const QString& agentName, const QString& modelName)
{
    for (auto& a : _agents) {
        if (a.name == agentName) {
            a.modelName = modelName;
            return;
        }
    }
}

void AgentRegistry::setAgentThinkingMode(const QString& agentName, const QString& thinkingMode)
{
    for (auto& a : _agents) {
        if (a.name == agentName) {
            a.thinkingMode = thinkingMode;
            return;
        }
    }
}

void AgentRegistry::setAgentContextMax(const QString& agentName, const QString& contextMax)
{
    for (auto& a : _agents) {
        if (a.name == agentName) {
            a.contextMax = contextMax;
            return;
        }
    }
}

QJsonArray AgentRegistry::agentListJson() const
{
    QJsonArray arr;
    for (const auto& a : _agents) {
        QJsonObject obj;
        obj[QStringLiteral("agentName")] = a.name;
        obj[QStringLiteral("description")] = a.description;
        obj[QStringLiteral("role")] = a.role;
        obj[QStringLiteral("modelName")] = a.modelName;
        obj[QStringLiteral("thinkingMode")] = a.thinkingMode;
        obj[QStringLiteral("contextMax")] = a.contextMax;
        arr.append(obj);
    }
    return arr;
}

// ═══════════════════════════════════════════════════════════
// 工具过滤
// ═══════════════════════════════════════════════════════════

QJsonArray AgentRegistry::getToolsForCurrentAgent(bool hasNodeEditor) const
{
    const auto* def = currentAgentDef();
    // 对齐 ZCode 的 embedded search 分支（embedded-search/capability.ts:21-44，
    // runtime/methods/embedded-search-branch.ts:11-26）：判据是「Bash 对当前 agent 可用
    // && 分支开关开启」。命中后 grep 工具不再下发 —— 同一件事有两个入口时，模型会挑
    // 那个需要多轮分页的。禁用 bash 的 agent（plan / explore / scout）走 direct 分支，
    // 工具是它们唯一的内容搜索入口，必须保留。
    const bool hideGrep = EmbeddedSearchBranch::usesShell(def ? def->allowBashTool : true);
    if (!def) {
        if (!hideGrep)
            return _toolDefs;
        QJsonArray out;
        for (const auto& tool : _toolDefs) {
            if (tool.toObject()[QStringLiteral("name")].toString() == QStringLiteral("grep"))
                continue;
            out.append(tool);
        }
        return out;
    }

    // ToolCategory 常量（与 AIChatDialog 中一致）
    static const QSet<QString> sEdit{
        QStringLiteral("write_file"),QStringLiteral("write"),
        QStringLiteral("edit_file"),QStringLiteral("edit_lines"),
        QStringLiteral("edit"),QStringLiteral("apply_patch")};
    static const QSet<QString> sBash{
        QStringLiteral("bash"),QStringLiteral("shell"),QStringLiteral("execute_command")};
    static const QSet<QString> sNodeEdit{
        QStringLiteral("create_node"),QStringLiteral("connect_nodes"),
        QStringLiteral("set_node_param"),QStringLiteral("move_node"),
        QStringLiteral("delete_node"),QStringLiteral("auto_layout"),
        QStringLiteral("save_flow"),QStringLiteral("new_flow"),
        QStringLiteral("create_function"),QStringLiteral("create_function_block"),
        QStringLiteral("load_image"),QStringLiteral("test_flow"),
        QStringLiteral("flow_build"),QStringLiteral("flow_run")};
    static const QSet<QString> sNode{
        QStringLiteral("list_models"),QStringLiteral("get_model_params"),
        QStringLiteral("get_node_params"),QStringLiteral("get_viewport"),
        QStringLiteral("list_nodes"),QStringLiteral("create_node"),
        QStringLiteral("connect_nodes"),QStringLiteral("set_node_param"),
        QStringLiteral("move_node"),QStringLiteral("search_models"),
        QStringLiteral("validate_flow"),QStringLiteral("get_flow_template"),
        QStringLiteral("auto_layout"),QStringLiteral("get_connection_rules"),
        QStringLiteral("list_nodes_with_routes"),QStringLiteral("get_node_doc"),
        QStringLiteral("delete_node"),QStringLiteral("get_flow_schema"),
        QStringLiteral("save_flow"),QStringLiteral("new_flow"),
        QStringLiteral("list_scripts"),QStringLiteral("get_script_detail"),
        QStringLiteral("create_function"),QStringLiteral("create_function_block"),
        QStringLiteral("load_image"),QStringLiteral("test_flow"),
        QStringLiteral("flow_catalog"),QStringLiteral("flow_read"),
        QStringLiteral("flow_check"),QStringLiteral("flow_build"),
        QStringLiteral("flow_run")};
    static const QSet<QString> sSceneFreeFlow{
        QStringLiteral("flow_catalog"),QStringLiteral("flow_read"),
        QStringLiteral("flow_check"),QStringLiteral("flow_build")};

    QJsonArray filtered;
    for (const auto& tool : _toolDefs) {
        auto obj = tool.toObject();
        QString name = obj[QStringLiteral("name")].toString();
        if (!def->allowEditTools && sEdit.contains(name)) continue;
        if (hideGrep && name == QStringLiteral("grep")) continue;
        if (!def->allowBashTool && sBash.contains(name)) continue;
        if (!def->allowEditTools && sNodeEdit.contains(name)) continue;
        // 这 4 个只碰文件（不建节点、不进场景），独立 AI 助手同样能用
        if (!hasNodeEditor && sNode.contains(name) && !sSceneFreeFlow.contains(name)) continue;
        filtered.append(obj);
    }
    return filtered;
}

QJsonArray AgentRegistry::filterToolsForSubagent(const AgentDef& subDef, const AgentDef& primaryDef,
                                                   bool hasNodeEditor) const
{
    bool finalAllowEdit = subDef.allowEditTools && primaryDef.allowEditTools;
    bool finalAllowBash = subDef.allowBashTool && primaryDef.allowBashTool;
    // 与主代理同一条判据，Bash 可用性取「子代理 && 主代理」的交集。
    const bool hideGrep = EmbeddedSearchBranch::usesShell(finalAllowBash);

    static const QSet<QString> sEdit{
        QStringLiteral("write_file"),QStringLiteral("write"),
        QStringLiteral("edit_file"),QStringLiteral("edit_lines"),
        QStringLiteral("edit"),QStringLiteral("apply_patch")};
    static const QSet<QString> sBash{
        QStringLiteral("bash"),QStringLiteral("shell"),QStringLiteral("execute_command")};
    static const QSet<QString> sNodeEdit{
        QStringLiteral("create_node"),QStringLiteral("connect_nodes"),
        QStringLiteral("set_node_param"),QStringLiteral("move_node"),
        QStringLiteral("delete_node"),QStringLiteral("auto_layout"),
        QStringLiteral("save_flow"),QStringLiteral("new_flow"),
        QStringLiteral("create_function"),QStringLiteral("create_function_block"),
        QStringLiteral("load_image"),QStringLiteral("test_flow"),
        QStringLiteral("flow_build"),QStringLiteral("flow_run")};
    static const QSet<QString> sNode{
        QStringLiteral("list_models"),QStringLiteral("get_model_params"),
        QStringLiteral("get_node_params"),QStringLiteral("get_viewport"),
        QStringLiteral("list_nodes"),QStringLiteral("create_node"),
        QStringLiteral("connect_nodes"),QStringLiteral("set_node_param"),
        QStringLiteral("move_node"),QStringLiteral("search_models"),
        QStringLiteral("validate_flow"),QStringLiteral("get_flow_template"),
        QStringLiteral("auto_layout"),QStringLiteral("get_connection_rules"),
        QStringLiteral("list_nodes_with_routes"),QStringLiteral("get_node_doc"),
        QStringLiteral("delete_node"),QStringLiteral("get_flow_schema"),
        QStringLiteral("save_flow"),QStringLiteral("new_flow"),
        QStringLiteral("list_scripts"),QStringLiteral("get_script_detail"),
        QStringLiteral("create_function"),QStringLiteral("create_function_block"),
        QStringLiteral("load_image"),QStringLiteral("test_flow"),
        QStringLiteral("flow_catalog"),QStringLiteral("flow_read"),
        QStringLiteral("flow_check"),QStringLiteral("flow_build"),
        QStringLiteral("flow_run")};
    static const QSet<QString> sSceneFreeFlow{
        QStringLiteral("flow_catalog"),QStringLiteral("flow_read"),
        QStringLiteral("flow_check"),QStringLiteral("flow_build")};

    QJsonArray filtered;
    for (const auto& tool : _toolDefs) {
        auto obj = tool.toObject();
        QString name = obj[QStringLiteral("name")].toString();
        if (name == QStringLiteral("task")) continue;
        // send_message 只给主代理：子代理没有可续聊的 agent 注册表（同一 dispatcher 的
        // 兄弟会话不共享），下发只会换来一次 unknown agentId。
        if (name == QStringLiteral("send_message")) continue;
        // 能用 bash 的子代理走 shell 的 grep 函数；禁用 bash 的（explore / scout）保留工具。
        if (hideGrep && name == QStringLiteral("grep")) continue;
        // visualize (Gen UI): 由主 dispatcher 的 executeVisualize 落盘、由主聊天渲染卡片，
        // 子代理既没有这条执行分支也没有卡片位置，下发只会换来一次失败调用。
        if (name == QStringLiteral("visualize")) continue;
        // recall / remember / forget (Personal Agent · Phase 1): the memory tools rely on
        // the originating session's botId/projectDir and the main agent's SyncMainThread
        // dispatch path. Subagents have neither (SubagentSession only understands
        // todowrite + FileToolEngine), so shipping them would only yield failed calls.
        // message_bot / list_bots (Phase 2) are excluded for the same reason — plus the
        // permission round-trip only exists on the main dispatcher.
        // create_bot (Phase 4) likewise: writing bots.json is a machine-level change
        // that must pass the user's permission dialog, which a subagent cannot show.
        // update_bot / stop_bot (bot management) and list_ai_models / list_secrets share
        // that shape: they resolve the caller's bot identity from the main session and/or
        // need the main interaction queue, neither of which a subagent has.
        // request_secret (Phase 3) likewise: its card is answered on the main interaction
        // queue, a subagent would suspend on an interaction nothing ever answers.
        if (name == QStringLiteral("recall")
            || name == QStringLiteral("remember")
            || name == QStringLiteral("forget")
            || name == QStringLiteral("message_bot")
            || name == QStringLiteral("list_bots")
            || name == QStringLiteral("create_bot")
            // list_groups / group_post (Phase 2 §4) share that shape too: a group round is
            // driven by the main dispatcher's turn machinery and its permission dialog.
            || name == QStringLiteral("list_groups")
            || name == QStringLiteral("group_post")
            || name == QStringLiteral("group_assign")
            || name == QStringLiteral("create_group")
            || name == QStringLiteral("update_group")
            || name == QStringLiteral("delete_group")
            || name == QStringLiteral("read_group_chat")
            // group_read_member_output / group_stop_member / group_reset_context (Phase 2 §4):
            // the admin's stuck-member handling reads the target's LIVE stream state through
            // its host session, aborts it, or wipes the member's group context — all live on
            // the main dispatcher/session machinery a subagent does not have.
            || name == QStringLiteral("group_read_member_output")
            || name == QStringLiteral("group_stop_member")
            || name == QStringLiteral("group_stop_all")
            || name == QStringLiteral("group_reset_context")
            || name == QStringLiteral("group_finish")
            || name == QStringLiteral("update_bot")
            || name == QStringLiteral("stop_bot")
            || name == QStringLiteral("delete_bot")
            || name == QStringLiteral("list_ai_models")
            || name == QStringLiteral("list_secrets")
            || name == QStringLiteral("read_own_chat")
            || name == QStringLiteral("ask_user")
            || name == QStringLiteral("list_capabilities")
            || name == QStringLiteral("save_capability")
            || name == QStringLiteral("delete_capability")
            || name == QStringLiteral("attach_capability")
            || name == QStringLiteral("detach_capability")
            || name == QStringLiteral("request_secret"))
            continue;
        if (!finalAllowEdit && sEdit.contains(name)) continue;
        if (!finalAllowBash && sBash.contains(name)) continue;
        if (!finalAllowEdit && sNodeEdit.contains(name)) continue;
        // 这 4 个只碰文件（不建节点、不进场景），独立 AI 助手同样能用
        if (!hasNodeEditor && sNode.contains(name) && !sSceneFreeFlow.contains(name)) continue;
        filtered.append(obj);
    }
    return filtered;
}

void AgentRegistry::appendTaskToolDef(QJsonArray& tools,
                                       const QString& currentAgent) const
{
    QJsonObject taskProps;

    // agent 参数：枚举 + 描述
    QJsonObject agentProp;
    agentProp[QStringLiteral("type")] = QStringLiteral("string");
    agentProp[QStringLiteral("description")] = QStringLiteral("Subagent name");
    QJsonArray agentEnum;
    QStringList agentAvail;
    for (const auto& a : _agents) {
        if (a.role == QStringLiteral("subagent") && a.parentAgents.contains(currentAgent)) {
            agentEnum.append(a.name);
            agentAvail.append(QStringLiteral("- %1: %2").arg(a.name, a.description));
        }
    }
    agentProp[QStringLiteral("enum")] = agentEnum;
    taskProps[QStringLiteral("agent")] = agentProp;

    // description 参数（可选）
    QJsonObject descProp;
    descProp[QStringLiteral("type")] = QStringLiteral("string");
    descProp[QStringLiteral("description")] = QStringLiteral("Brief 3-5 word description of what the subagent should do");
    taskProps[QStringLiteral("description")] = descProp;

    // prompt 参数
    QJsonObject promptProp;
    promptProp[QStringLiteral("type")] = QStringLiteral("string");
    promptProp[QStringLiteral("description")] = QStringLiteral("Detailed task description prompt for the subagent");
    taskProps[QStringLiteral("prompt")] = promptProp;

    // model 参数（可选）：覆盖该任务使用的模型，不填则用子代理定义里的模型
    QJsonObject modelProp;
    modelProp[QStringLiteral("type")] = QStringLiteral("string");
    modelProp[QStringLiteral("description")] = QStringLiteral(
        "Optional model display name (from the model config) to run this task on. "
        "Leave empty to use the model configured for the subagent.");
    taskProps[QStringLiteral("model")] = modelProp;

    // run_in_background 参数（可选）：异步启动，立即返回 agentId，完成时走通知
    QJsonObject backgroundProp;
    backgroundProp[QStringLiteral("type")] = QStringLiteral("boolean");
    backgroundProp[QStringLiteral("description")] = QStringLiteral(
        "Set to true to run this subagent in the background. The tool returns immediately "
        "with an agentId; you will be notified when the subagent completes. Use send_message "
        "with that agentId to continue the same subagent later.");
    taskProps[QStringLiteral("run_in_background")] = backgroundProp;

    // tool description
    QString toolDesc = QStringLiteral(
        "Launch a subagent to perform a specific task independently. "
        "The subagent runs in its own context and returns its output. "
        "Use for codebase exploration, research, or parallel task execution.\n\n"
        "When to use the Task tool:\n"
        "- When doing codebase exploration or research (delegate to explore/scout)\n"
        "- For independent parallel subtasks that don't depend on each other\n"
        "- When the subagent's description matches the task at hand\n"
        "- Launch multiple subagents concurrently whenever possible\n\n"
        "When NOT to use the Task tool:\n"
        "- If you need to read a specific file, use Read or Glob directly\n"
        "- If you are searching for a specific class/function definition, use Glob/Grep directly\n"
        "- If the task does not match any subagent's description\n"
        "- For simple questions that you can answer immediately\n\n"
        "Usage notes:\n"
        "- Each subagent starts with a fresh context\n"
        "- Clearly specify if the subagent should write code or just do research\n"
        "- The subagent's output is returned as <task_result> - summarize it for the user\n"
        "- Set run_in_background=true to launch asynchronously: the tool returns an agentId immediately and you will be notified when it completes\n"
        "- To continue a previously launched subagent, use send_message with its agentId (its context is preserved)\n"
        "- If the subagent description mentions proactive use, use it without waiting for the user to ask\n\n"
        "Example:\n"
        "  task(agent=\"explore\", description=\"Find image processing files\", "
        "prompt=\"Search the codebase for files related to image processing using glob and grep\")\n\n"
        "Available subagents:\n%1")
        .arg(agentAvail.isEmpty() ? QStringLiteral("(none)") : agentAvail.join('\n'));

    QJsonObject taskTool;
    taskTool[QStringLiteral("name")] = QStringLiteral("task");
    taskTool[QStringLiteral("description")] = toolDesc;
    QJsonObject schema;
    schema[QStringLiteral("type")] = QStringLiteral("object");
    schema[QStringLiteral("properties")] = taskProps;
    QJsonArray required;
    required.append(QStringLiteral("agent"));
    required.append(QStringLiteral("prompt"));
    schema[QStringLiteral("required")] = required;
    taskTool[QStringLiteral("parameters")] = schema;
    tools.append(taskTool);
}

void AgentRegistry::appendSendMessageToolDef(QJsonArray& tools) const
{
    QJsonObject props;

    QJsonObject toProp;
    toProp[QStringLiteral("type")] = QStringLiteral("string");
    toProp[QStringLiteral("description")] = QStringLiteral(
        "agentId returned by the task tool (agent_...). The subagent resumes with its previous context.");
    props[QStringLiteral("to")] = toProp;

    QJsonObject summaryProp;
    summaryProp[QStringLiteral("type")] = QStringLiteral("string");
    summaryProp[QStringLiteral("description")] = QStringLiteral(
        "Optional 5-10 word recap of the follow-up, used in the notification.");
    props[QStringLiteral("summary")] = summaryProp;

    QJsonObject messageProp;
    messageProp[QStringLiteral("type")] = QStringLiteral("string");
    messageProp[QStringLiteral("description")] = QStringLiteral(
        "The follow-up message for the subagent.");
    props[QStringLiteral("message")] = messageProp;

    QJsonObject schema;
    schema[QStringLiteral("type")] = QStringLiteral("object");
    schema[QStringLiteral("properties")] = props;
    QJsonArray required;
    required.append(QStringLiteral("to"));
    required.append(QStringLiteral("message"));
    schema[QStringLiteral("required")] = required;

    QJsonObject tool;
    tool[QStringLiteral("name")] = QStringLiteral("send_message");
    tool[QStringLiteral("description")] = QStringLiteral(
        "Send a follow-up message to a subagent you launched earlier, identified by the "
        "agentId returned by the task tool. The subagent resumes with its previous context "
        "and runs in the background; you will be notified when it finishes. If it is still "
        "running, the message is queued and delivered as soon as its current turn ends. Use "
        "this instead of launching a fresh task when you want to continue the same agent.");
    tool[QStringLiteral("parameters")] = schema;
    tools.append(tool);
}

// ═══════════════════════════════════════════════════════════
// Subagent 启动
// ═══════════════════════════════════════════════════════════

void AgentRegistry::launchSubagentDirectly(const QString& agentName, const QString& prompt)
{
    if (_subagentLauncher) _subagentLauncher(agentName, prompt);
    Q_EMIT subagentLaunchRequested(agentName, prompt);
}

// ═══════════════════════════════════════════════════════════
// 提及解析（@agent 语法）
// ═══════════════════════════════════════════════════════════

AgentRegistry::MentionResult AgentRegistry::parseMention(const QString& message,
                                                          const QSet<QString>& enabledSkills) const
{
    static QRegularExpression re(QStringLiteral("@([\\w-]+)"));
    auto match = re.match(message);
    if (!match.hasMatch()) return {false, {}, message};

    QString mentioned = match.captured(1);
    for (const auto& a : _agents) {
        if (a.role == QStringLiteral("subagent") && a.name == mentioned) {
            QString prompt = message;
            prompt.remove(match.capturedStart(), match.capturedLength());
            return {true, mentioned, prompt.trimmed()};
        }
    }
    // Check skills
    if (enabledSkills.contains(mentioned)) {
        QString prompt = message;
        prompt.remove(match.capturedStart(), match.capturedLength());
        return {true, mentioned, prompt.trimmed(), true};
    }
    return {false, {}, message};
}
