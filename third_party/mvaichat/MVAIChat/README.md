# MVAIChat — AI 聊天后端模块（C++ / Qt 6）

> 本 README 面向 AI 助手与开发者，提供完整的文件→功能索引，阅读后可快速定位代码，无需重新全量探索 codebase。

## 1. 模块概述

C++/Qt 动态库（`MVAIChat.dll`），AI 聊天功能的**后端核心**。UI 不是 QWidget，而是宿主在 `MarkdownRender`（QWebEngine）的前端页面（见 `MV/assistant-ui-build`），本模块通过 QWebChannel 与前端双向通信。

核心能力：
- **多工程 × 多会话**并行聊天（ProjectRegistry → ProjectContainer → ChatSessionRegistry → ChatSession）
- **多 Provider 流式对话**：OpenAI `/v1/chat/completions`（DeepSeek/通义/Kimi 等）、Anthropic `/v1/messages`、OpenAI `/v1/responses` 三种协议统一
- **Agentic 工具调用**：文件读写/搜索/bash/终端/git/MCP/微信 等工具，权限引擎 + 沙盒 + 交互确认
- **子代理**（SubagentSession + 并发组）、**上下文压缩**（CompactionManager）、**长期记忆**（MemoryMaintainer）、**todo/问题/目录外确认**等交互机制
- **Git 工作台 / 终端 (ConPTY) / 文件树 / 定时任务 / 微信个人号桥 / Goal 自治模式 / spec→design→task 工作流**

## 2. 工程文件与依赖

| 项 | 值 |
|---|---|
| 构建 | `MVAIChat.pro`：`TEMPLATE = lib`（动态库）、C++17、输出 `MVAIChat.dll` |
| Qt 模块 | core gui widgets svg xml svgwidgets concurrent qml serialport charts webenginewidgets network |
| 宏 | `MVAICHAT_LIBRARY`、`ENABLE_ENCODER_GENERIC`、`STANDALONE_AI`（定义时禁用 Flow/节点引擎相关代码） |
| 内部依赖 | **MVUtilAI**（FileToolEngine、Configuration 等基础服务）、**MarkdownRender**（AIChatRender、MarkdownView——QWebEngine 前端宿主）、**QZXing**（二维码） |
| 第三方源码 | tree-sitter + tree-sitter-bash（bash 语法解析，供权限评估） |
| 资源 | `MVAIChat.qrc` 打包 `prompts/*.txt`（31 个系统提示词） |

## 3. 架构分层

```
AIChatDialog（宿主单例，多工程×多会话调度中枢，~7600 行）
 ├── AIChatDialogUiBinder（AIChatRender 信号 → AIChatDialog 槽，8 组绑定）
 ├── ProjectRegistry（<AppData>/projects.json 持久化）
 │    └── ProjectContainer（每工程：FileToolEngine/GitManager/FileChangeTracker/WechatController）
 │         └── ChatSessionRegistry → ChatSession（per-session 状态容器）
 │              ├── AIChatManager → ChatHistory / CompactionManager / FileSnapshotManager
 │              ├── AIChatStreamController（流状态机）→ SSEStreamClient → AIStreamProcessor
 │              │        └── AIProvider（抽象）→ OpenAIProvider / AnthropicProvider / OpenAIResponsesProvider
 │              ├── ToolExecutionDispatcher（工具调度）→ PermissionEngine/BashPermissionEvaluator
 │              │        ├── AsyncToolWorker（线程池）/ ToolStream / ToolResultCollector
 │              │        ├── InteractionWaitManager（交互挂起：提问/确认/目录外）
 │              │        └── SubagentSession / ConcurrentSubagentGroup（子代理）
 │              ├── PromptComposer（分层系统提示词）→ PromptOptimizer/TokenOptimizer
 │              ├── MemoryMaintainer（长期记忆）/ AIChatTitleGenerator（自动标题）
 │              └── TodoListModel / FileChangeTracker / 交互状态 / 排队消息
 ├── AgentRegistry（agent 定义+提示词）/ SkillManager（技能）/ MCPManager（MCP 客户端）
 ├── GitManager / TerminalManager+ConPtyProcess / FileManagerPanel / SlashCommandHandler
 ├── WechatBridge + WechatController（微信个人号桥）
 ├── SpecWorkflowController / GoalModeController / ScheduledTaskManager
 └── FlowBuildPromptProvider / FlowValidationLoop（仅非 STANDALONE_AI 编译）
```

## 4. 文件索引

### 4.1 主控层

| 文件 | 功能 | 关键接口 |
|---|---|---|
| `AIChatDialog.h/.cpp` (~7600 行) | **模块中枢**：showDialog 启动、Provider 选择（apiType→openai/anthropic/openai-responses）、多工程×多会话调度（onSwitchProject/onSwitchSession/onOpenProjectByDir/onCreateNewSession）、AI 流式主循环（startStreaming/handleStreamFinished）、工具执行编排（executeToolCalls/onAllToolCallsCompleted）、交互弹窗路由（confirmInteraction/answerInteraction 按 interactionId 定位会话）、压缩（startCompaction/maybeAutoCompact）、Goal/Spec 工作流、微信桥、托盘/后台模式、AI 自动命名（maybeAutoTitleCurrentSession + 排队）、长期记忆自动维护（maybeAutoMaintainMemory + 游标增量） | Q_INVOKABLE：`answerQuestion`、`answerOutsideDirConfirm`、`answerOutsideDirAlwaysAllow`、`setAutoAllowOutsideDir`、`startWechatBridge/stopWechatBridge/wechatStatus/wechatLastError/wechatLoggedInUser/wechatQRCodeData/sendWechatMessage/sendWechatFile/wechatLogout/wechatLogin`；信号：`insertCodeRequested`、`getShowTips`。**注意：不直接注册 QWebChannel，经 AIChatRender 间接暴露** |
| `AIChatDialogUiBinder.cpp` (~2000 行) | UI 初始化 + AIChatRender 信号→AIChatDialog 槽的全部连接。`setupChatRenderConnections()` 按职责拆 8 组：bindHistoryNavigation（rewind/refresh/branch/dismissSubagent）、bindAttachmentsAndMessageInput、bindAgentsAndCommandsCatalog、bindConfigAndDirectoryTree、bindChatListAndProjectLifecycle、bindMediaAndPromptOptimize、bindTerminal、bindGitAndSystem。模式：lambda 内 `withSessionContext` 包会话上下文，防后台会话回调串扰 | `setupChatRenderConnections` |
| `AIChatHelper.h/.cpp` (~2800 行) | **纯函数工具命名空间**（无类）：聊天记录 ZIP 导出/导入（手写 stored 格式，无 QuaZip）、chatHistoryToMarkdown、defaultApiUrl/defaultModelName、normalizeEndpointUrl（baseUrl 自动补 `/v1/chat/completions`、`/responses`、`/messages`）、truncateToolOutput、工具图片落盘（spillImagesToDisk）、buildRequestConfig（SSE 请求头：Anthropic 用 `x-api-key`+`anthropic-version`，其他 Bearer）、analyzeHttpError（429/5xx/网络错误退避重试）、diagnoseSummaryError、detectFileEncoding、scanProjectStructure、buildUsageStatistics、transcribeAudio（Whisper multipart，失败回退 Windows SAPI）、buildToolDefinitions、buildAssistantMessage、parseFileReference | 命名空间函数 |
| `AIChatManager.h/.cpp` | 历史管理统一入口：getEffectiveHistory（含压缩处理）、sendMessage/appendUserMessage/rewindToMessage/applyRewindFiles/commitRevert/cropHistory/trimUnbalancedHistory/saveChat/loadChat/applySummaryResult/transitionToPlanBuild/tokenUsageJson | 同上 |
| `AIChatStreamController.h/.cpp` | 流状态集中管理：accumulated/thinking/content/finishReason/firstTokenMs/流节流 QTimer/HTTP 重试计数/工具调用签名记录；**doom-loop 检测主对话阈值 20 次**（kDoomLoopThreshold）、kToolCallRetryLimit=200 | 信号：textDelta/reasoningDelta/toolCallDetected/requestFinished/requestFailed/runningToolChanged |
| `AIChatTitleGenerator.h/.cpp` | AI 对话标题生成：simpleComplete 非流式路径，busy 时单请求限制（调用方排队），cleanTitleText 清洗 | — |

### 4.2 会话/工程模型

| 文件 | 功能 |
|---|---|
| `ChatSession.h/.cpp` | 单个对话会话，所有 per-session 状态容器：sendMessage（@mention 解析→skill/子代理直发；附件图片；文件引用解析；detectedPaths 提取）、newChat/loadChat/saveChat/aiStop/rewindToMessage；per-session 配置快照（projectDir/modelName/thinkingMode/currentAgent/apiUrl/apiKey/model/apiType/contextLimit/outputLimit——修复多会话串扰）；per-session 交互状态（pendingQuestion/bashConfirm/outsideDirConfirm）、排队消息队列、工具轮文件快照（originalFileContentsBeforeToolCall）；信号 messagesUpdated/streamingUpdate/runningChanged/currentChatChanged/completed/todosUpdated |
| `ChatSessionRegistry.h/.cpp` | 单工程内会话注册表（createSession/openSession/closeSession/activeSession），信号 sessionCreated/sessionClosed/activeSessionChanged |
| `SessionContextReader.h/.cpp` | 引用会话上下文检索（移植 ZCode read-session-context.ts）：query 评分（含中文二元切分）、handoff 取尾 / relevance 选段两种策略、字符预算钳制 [4K, 48K]（默认 24K）；被 `read_session_context` 工具调用（ToolExecutionDispatcher），只读本工程会话目录。模型侧抽取/综合二次推理层未接入，返回有界本地材料 |
| `ProjectContainer.h/.cpp` | 工程容器：持共享服务（FileToolEngine/GitManager/FileChangeTracker/WechatController）+ 本工程 ChatSessionRegistry |
| `ProjectRegistry.h/.cpp` | 多工程注册表，持久化 `<AppData>/projects.json`（打开顺序+active 工程+每工程会话列表），启动恢复 |
| `ProjectContext.h/.cpp` | 轻量项目上下文（目录/显示名/自定义名），兼容旧路径 |

### 4.3 AI 服务层（HTTP 通信核心）

| 文件 | 功能 | 关键接口 |
|---|---|---|
| `AIProvider.h` | 抽象基类，统一多 Provider 协议差异：formatTools/formatToolChoice（工具 schema）、setAuthHeaders（鉴权头）、extractToolCall、buildToolResult、buildRequestBody、normalizeMessages（历史清洗）、parseStreamLine（SSE 行解析）、isStreamDone、extractTokenUsage、simpleComplete（非流式单次补全，标题/摘要用）；特性开关 needsMaxTokens/systemAsTopLevelField/toolResultsInUserMessage；信号 simpleCompleteFinished(ok, text, errorMessage) | 纯虚接口 |
| `OpenAIProvider.h/.cpp` | `/v1/chat/completions` 兼容（DeepSeek/OpenAI/通义/Kimi 等）：messages[] + 顶层 stream:true + stream_options.include_usage + thinking:{type}/reasoning_effort 映射（某些模型跳过 thinking）；normalizeMessages 清洗 display 字段、tool_calls 校验、MCP 图片拆 user 消息 | — |
| `AnthropicProvider.h/.cpp` | `/v1/messages`：x-api-key 头、system 顶层字段、anthropic-blocks 流式事件、tool_result 块 | — |
| `OpenAIResponsesProvider.h/.cpp` | `/v1/responses` 新版：顶层 input+instructions、扁平工具 schema、function_call/function_call_output item、强类型 SSE 事件（response.output_text.delta 等） | — |
| `AIStreamProcessor.h/.cpp` | 流事件规范化：各家 SSE 行统一转 `StreamEvent`（枚举 18 种：TextDelta/ReasoningDelta/ToolInputDelta/ToolCall/RequestFinish/ProviderError…）；SSE 格式自动探测（OpenAI vs Anthropic）；usage 合并（Anthropic 跨 message_start/message_delta）；token 估算静态函数 | `StreamEvent`、`StreamEventType` |
| `SSEStreamClient.h/.cpp` | QNetworkReply POST 流式客户端：缓冲按行切割→AIStreamProcessor.processLine→发 eventReceived；HTTP≥400 原始 body 存 buffer 不解析；支持 abort/transferTimeout/HTTP 重试（最多 2 次，保存 retryUrl/retryBody/retryHeaders） | 信号：streamReadStarting/eventReceived/streamReadyRead/streamFinished(ErrorInfo) |

### 4.4 配置管理

| 文件 | 功能 |
|---|---|
| `AIConfigManager.h/.cpp` | AI 配置集中管理：apiUrl/apiKey/model/modelName/apiType/thinkingMode/currentAgent、projectDir/projectCustomNames、models/catalogModels/agentModels（agent→model 映射）/agentThinkingModes/agentPersonas、modelContextLimit/modelOutputLimit、chatLogEnabled/wechatAutoStart/ponytailEnabled/customSystemPrompt/maxConcurrentSessions、webSearch 全套（provider/exa/parallel/deepseek key+baseUrl）、语音 ASR 全套（provider/apiUrl/apiKey/model）；fetchModelsCatalog() 从 models.dev/api.json 拉模型目录；常量 kOutputTokenMax=384000、kCompactionBuffer=20000 |

### 4.5 工具执行链

| 文件 | 功能 |
|---|---|
| `ToolExecutionTypes.h` | 纯数据结构：SandboxMode（ReadOnly/WorkspaceWrite/DangerFullAccess）、ApprovalPolicy（Untrusted/OnFailure/OnRequest/Never）、ExecutionStrategy（SyncMainThread/AsyncWorkerThread/InteractiveBlocking/ConcurrentSubagent）、InteractionType（BashConfirm/Question/OutsideDirConfirm）、ToolCallRequest/ToolCallResult（displayName() 工具名→READ/WRITE/BASH/GREP 标签映射）、PendingInteractionContext、ConcurrentSubagentContext |
| `ToolExecutionDispatcher.h/.cpp` | 工具调度中枢（每会话一个）：executeAll 按策略分发（同步/异步线程池/交互阻塞/并发子代理）、**doom-loop 3 层检测**（自身短窗口 3 次）、权限评估（PermissionEngine + BashPermissionEvaluator + 目录外检查）、交互挂起（InteractionWaitManager）、MCP/节点/文件工具执行、写锁（FileChangeTracker::acquireWriteLock） | 信号：toolResultReady/allToolCallsCompleted/interactionRequired/subagentHistoryUpdated/doomLoopExempted |
| `ExecutionStrategyRegistry.h/.cpp` | 工具名→执行策略注册表（createDefault 预置） |
| `AsyncToolWorker.h/.cpp` | QThread 线程池执行工具，看门狗超时（主代理无限/子代理 5 分钟），取消经 QSharedPointer\<QAtomicInt\> cancelFlag |
| `ToolResultCollector.h/.cpp` | 按 originalIndex 有序收集工具结果，全部到达后标记完成 |
| `ToolStream.h/.cpp` | 流式工具参数累积（按 block key），finish() 产出完整 JSON |
| `InteractionWaitManager.h/.cpp` | 交互挂起/恢复队列（主代理弹窗不设超时） |
| `PermissionEngine.h/.cpp` | OpenCode 风格规则引擎：PermissionRule{permission, pattern, action(Allow/Ask/Deny)}，wildcardMatch 通配匹配，loadDefaults |
| `BashPermissionEvaluator.h/.cpp` | bash 命令权限评估：tree-sitter 解析 AST→提取路径参数→判断 CWD/FILES 集合、外部目录、动态参数；支持 bash/PowerShell/cmd 三种 shell |
| `BashAstParser.h/.cpp` | tree-sitter-bash 封装（parseCommands/getPartTexts） |
| `BashArity.h/.cpp` | 命令前缀匹配（"npm run dev"→3 tokens） |

### 4.6 子代理

| 文件 | 功能 |
|---|---|
| `SubagentSession.h/.cpp` | 子代理会话（独立于主对话）：构造注入 agentDef/filteredTools/provider/沙盒配置/persona；start() 独立 SSE 流 + 工具循环（sendRequest→executeSubagentTools→continueExecuteSubagentTools）；**doom-loop 阈值 10 次、m_maxToolCalls 默认 200、超时 30 分钟/SSE 5 分钟**；**到限收尾轮**：工具次数上限/整体时限/死循环触顶时剥离工具再发一轮「只输出结论」的无工具请求（收尾轮自身上限 2 分钟，仍无产出则用已累积内容兜底），子代理不会空手退出；异步权限批量检查（全事件驱动无 QEventLoop）；question 工具交互；流程修复循环（_maxRepairIterations=3）；m_streamProcessor 复用 AIStreamProcessor | 信号：textDelta/thinkingDelta/finished/toolRunning/permissionRequired/questionRequired/historyUpdated |
| `ConcurrentSubagentGroup.h/.cpp` | 并发子代理组（task 工具一次启动最多 10 个）：launchAll 排队调度、超时 120s、persona 随机分配（同批不重复） | 信号：subagentFinished/allSubagentsCompleted/permissionRequired/questionRequired |
| `GoalEvaluator.h/.cpp` | Goal 模式独立评估器：用 SubagentSession 跑独立评估模型（执行/评估模型分离架构），parseVerdict 解析裁决（Continue/Done/Blocked） |

### 4.7 历史/压缩/文件追踪

| 文件 | 功能 |
|---|---|
| `ChatHistory.h` | 不可变版本化消息历史：每次修改 _version++ 发 historyChanged；findSummaryPairEnd 摘要对检测；makeUserMsg/makeAssistantMsgWithThink 便捷构建 |
| `CompactionManager.h/.cpp` | 压缩点管理：points/compactedHistory/previousSummary/chatTailIdx；appendPoint()/buildConvText()/cropToIndex()/clearAll |
| `CompactionPoint.h` | CompactionPoint 结构 + CompactionMarker 常量（`[上下文压缩]`/`[上下文摘要]`/英文版） |
| `CompactionTypes.h` | CompactionTrigger{Manual, Auto} + CompactionRequest{trigger, silent} |
| `FileChangeTracker.h/.cpp` | 工具写入文件变更追踪：trackFileChange/undoFileChange/acceptFileChange/undoAllAfterIndex（rewind 回滚）；会话级写锁（acquireWriteLock/releaseWriteLock 防同工程两会话改文件冲突）；QReadWriteLock 线程安全 |
| `FileChangeEntry.h` | 变更条目结构（filePath/addedLines/originalContent/wasCreated/accepted/snapshotId） |
| `FileSnapshotManager.h/.cpp` | 单文件原始内容增量快照（saveIncrementalSnapshot/loadIncrementalSnapshot/removeIncrementalSnapshot），目录 `<chatFileDir>/rewind_snapshots` |

### 4.8 Prompt / Token

| 文件 | 功能 |
|---|---|
| `PromptComposer.h/.cpp` | 分层系统提示词组装：composeLayered（identity + env 节 + 日期节 + git 节 + compileEnv 节 + 沙盒节 + agent/skill 附加 + 记忆文件注入）；loadMemory 读 `<AppData>/memory.md`（全局）+ `<projectDir>/.memory.md`（项目）；loadProjectInstructions（项目指令文件） |
| `PromptOptimizer.h/.cpp` | 独立非流式 prompt 重写（30s 超时，同一时间仅一个请求，OpenAI/Responses/Anthropic 三种 body 构建） |
| `TokenOptConfig.h/.cpp` | token 优化参数（pruneMinimum=20000/pruneProtect=40000/tailTurns=2/compactionAuto=true/maxLines=2000 等），Configuration("textEditor") 持久化 |
| `TokenOptimizer.h/.cpp` | detectOverflow（溢出检测）/applyCaching（缓存标记） |
| `TokenUsageTracker.h/.cpp` | TokenUsage/CumulativeTokenUsage 累计，usageUpdated 信号 |
| `PartialJsonParser.h/.cpp` | 流式半截 JSON 解析 + 修复（parseWithRepair） |

### 4.9 记忆/Agent/Skill/MCP

| 文件 | 功能 |
|---|---|
| `MemoryMaintainer.h/.cpp` | 长期记忆自动维护：每轮对话后静默调模型提取稳定事实，返回 append/remove 编辑指令（v1 纯追加 / v2 编辑指令双格式兼容）；parseSummaryResponse/applyUpdate 静态函数；30s 超时 |
| `AgentDef.h` | Agent 定义结构（name/description/mode/role/allowEditTools/allowBashTool/isAgentic/extraPrompt/parentAgents/modelName/thinkingMode） |
| `AgentRegistry.h/.cpp` | Agent 定义与 system prompt 模板管理：initAgents（内置 build/plan/explore/general/scout/spec-writer/designer/task-planner 等）、loadPromptFromFile（外部文件 > qrc 双机制）、getToolsForCurrentAgent/filterToolsForSubagent（子代理工具过滤）、parseMention（@agent 提及解析）、全部 system_*.txt 加载 | 信号：currentAgentChanged/subagentLaunchRequested |
| `SkillDef.h` | 技能定义结构 |
| `SkillManager.h/.cpp` | 技能（SKILL.md/skill.json）安装管理：本地/远程 git/子目录安装、启用禁用、JSON 持久化 | 信号：skillInstalled/skillListChanged |
| `MCPDef.h` | MCP 配置结构（local stdio / remote http-sse + OAuth） |
| `MCPManager.h/.cpp` | MCP 客户端管理：配置 CRUD/启用/持久化/侧车生命周期 |
| `MCPNodeBridge.h/.cpp` | 通过 QProcess 启动 Node.js 侧车进程，stdin/stdout 走 JSON-RPC 2.0（换行分隔），callToolSync 用 QEventLoop 同步等待；OAuth 授权流程（authUrlReceived） |

### 4.10 前端辅助（QWebChannel 桥接对象）

| 文件 | 功能 |
|---|---|
| `GitManager.h/.cpp` | 全 Q_INVOKABLE git 操作（status/branches/log/initRepo/stage/commit/push/pull/stash/cherryPick/rebase/checkoutBranch/fileDiff/ignoredPaths/getGitConfig/getGitRemote 等），同步执行 runGit，gitChanged 信号。**已知缺陷：全局唯一实例不随工程切换** |
| `TodoListModel.h/.cpp` | todo 列表（addItem/cycleStatus/removeItem/replaceForOwner/clearForOwner——按 ownerKey 隔离主子代理），JSON 文件持久化 |
| `FileManagerPanel.h/.cpp` | 左侧文件树面板（QFileSystemModel 树/列表双视图 + Git 状态图标委托） |
| `FileTreeFilter.h/.cpp` | 文件树搜索（三阶段异步：后台 QDirIterator 扫描→增量 fetchMore→增量 setRowHidden，防 UI 卡顿） |
| `FileSelectPopup.h/.cpp` | @文件 引用弹出选择器 |
| `TerminalManager.h/.cpp` | QProcess 终端注册表（allocateId/registerProcess/takeProcess/killAll） |
| `ConPtyProcess.h/.cpp` | 跨平台伪终端：Windows ConPTY（CreatePseudoConsole，Win10 1809+）/ Unix forkpty；start/write/resize/kill/readyRead |
| `SlashCommandHandler.h/.cpp` | 斜杠命令注册中心：commandsJson/parseCommand/handleCommand | 信号：compactRequested/initRequested/specRequested/reviewRequested/newRequested/goalRequested/goalLifecycleRequested |

### 4.11 微信桥

| 文件 | 功能 |
|---|---|
| `WechatBridge.h/.cpp` | 微信个人号协议 HTTP 客户端：扫码登录（QR 轮询）、消息长轮询（35s）、CDN 文件上传下载（AES 加密）、typing 指示器（ticket 缓存 24h）、连续失败退避（3 次→30s→暂停 1h）、账号持久化到 stateDir |
| `WechatController.h/.cpp` | 桥的包装：状态查询/回复缓冲/打字 keepalive/待确认（bash/outside/子代理）管理 | 信号：messageReceived/attachmentReceived/verifyCodeRequired |

### 4.12 工作流 / 定时任务 / 流程构建

| 文件 | 功能 |
|---|---|
| `SpecWorkflowController.h/.cpp` | spec→design→task→execute 四步审批流 | 信号：stepStarted/workflowCompleted |
| `GoalModeController.h/.cpp` | /goal 自治循环状态机（State: Idle/Pursuing/Paused/Completed/Blocked；evaluateTurn 检测 `<goal-complete>`/`<goal-blocked>` 标记 + 迭代上限 40；外部评估器裁决 applyExternalVerdict；stripGoalMarkers 剥离标记） |
| `ScheduledTaskManager.h/.cpp` | 定时任务调度器（单例，1s tick）：once/daily/interval/cron 四种 rule（computeNextRun 纯函数）；Q_INVOKABLE 桥接（scheduledTasksJson/addTaskJson/recordRunJson）；触发回调由 AIChatDialog 注册（onScheduledTrigger 后台会话执行） |
| `FlowBuildPromptProvider.h/.cpp` | （非 STANDALONE_AI）组合流程构建 system prompt（参考 .flow 文件示例 + 步骤引导），isFlowBuildIntent 意图检测 |
| `FlowContextProtector.h/.cpp` | （非 STANDALONE_AI）markFlowContextProtected 标记流程上下文保护 |
| `FlowValidationLoop.h/.cpp` | （非 STANDALONE_AI）节点引擎验证循环（validateAndFormatErrors/validationComplete） |

### 4.13 工程/资源/其他

| 文件 | 功能 |
|---|---|
| `MVAIChat.pro` | 工程文件（见第 2 节） |
| `MVAIChat.qrc` | 打包 prompts/*.txt |
| `MVAIChat_global.h` | 导出宏 MVAICHAT_EXPORT，版本 1.0.0 |
| `prompts/` | 31 个提示词 txt：7 个 agent 定义（plan/explore/general/scout/spec-writer/designer/task-planner）+ 24 个 system 模板（工具指令/子代理指令/输出格式/语言上下文/摘要/压缩/spec 四步/goal/微信规则/ponytail/harness 等）；加载时**外部文件优先于 qrc** |
| `tree-sitter/` | tree-sitter + tree-sitter-bash C 源码（权限评估用） |
| `verify_*.py` | 调试脚本（400 错误对比/工具显示/normalize 等，非产品代码） |
| `MVAIChat.vcxproj(.filters)` | VS 工程（qmake 生成物） |
| `build_*.bat / *.log / Makefile*` | 构建脚本与日志（非产品代码） |

## 5. 关键机制速查

### 5.1 与前端通信
- 前端调用：前端 `bridge.ts` 经 `window.__aiChatObj` 调 AIChatRender 注册的 Q_INVOKABLE 方法（AIChatDialog 不直接暴露，由 `MarkdownRender::AIChatRender` 中转；绑定逻辑在 `AIChatDialogUiBinder.cpp`）
- 后端推送：信号经 QWebChannel 转发前端；另有 runJavaScript 同步事件（streamingupdate/toolupdate/promptappend 等）
- **会话上下文约定**：所有 UI 回调经 `withSessionContext` 定位归属会话，保证后台会话不串扰

### 5.2 流式请求链路
```
ChatSession.sendMessage → AIChatStreamController.startStreaming
  → AIProvider.buildRequestBody（按 apiType 分发）
  → SSEStreamClient（QNetworkReply POST，行缓冲，HTTP 重试×2）
  → AIStreamProcessor（SSE 格式自动探测 → StreamEvent 统一事件）
  → AIChatStreamController 累积 → streamingUpdate 信号 → 前端 StreamingContent
```

### 5.3 工具执行链路
```
AI 响应含 tool_calls → AIChatStreamController → ToolExecutionDispatcher.executeAll
  → ExecutionStrategyRegistry 查策略（sync/async/交互/子代理）
  → 权限评估（PermissionEngine 规则 + BashPermissionEvaluator AST + 目录外检查）
  → 执行（AsyncToolWorker 线程池 / MCP / 文件工具）→ ToolResultCollector 有序收集
  → 结果回填 → 下一轮请求（doom-loop 检测防死循环：主代理 20 次 / 子代理 10 次 / 短窗口 3 次）
```

### 5.4 上下文压缩（长对话）
溢出检测（TokenOptimizer + kCompactionBuffer=20000）→ CompactionManager 生成摘要点（`[上下文压缩]`）→ 历史裁剪 + ChatHistory 版本化 → 前端显示压缩点分隔线；回退只发生在用户消息上（非破坏性、messageID 寻址），压缩点不是回退目标。

### 5.5 子代理
`@agent` 提及或 task 工具 → AgentRegistry 过滤工具 → SubagentSession 独立 SSE 流 + 工具循环；todo 按 ownerKey 分流；结果以 `subagentHistory` 消息回到主对话；并发组最多 10 个。

### 5.6 配置持久化
AIConfigManager 字段 ↔ 前端 `setConfig`（300ms 防抖）↔ 后端 Configuration("textEditor")（MVUtilAI）持久化；会话切换前前端 flush 防串扰。

## 6. 前后端文件对应关系

| 前端 (assistant-ui-build) | 后端 (MVAIChat) | 职责 |
|---|---|---|
| `bridge.ts` / `App.tsx` | `AIChatDialog` + `AIChatRender`（MarkdownRender） | 通信桥 / 调度中枢 |
| `StreamingContent.tsx` | `AIChatStreamController` + `SSEStreamClient` | 流式输出 |
| `SubagentBlock.tsx` / `TodoPanel.tsx` | `SubagentSession` / `ConcurrentSubagentGroup` / `TodoListModel` | 子代理与 todo |
| `SettingsPage.tsx` | `AIConfigManager` | 配置 |
| `GitView.tsx` | `GitManager` | Git 工作台 |
| `TerminalView.tsx` | `TerminalManager` + `ConPtyProcess` | 终端 |
| `ChatList.tsx` / `runtimeStore` | `ProjectRegistry` / `ChatSessionRegistry` | 多工程×多会话 |
| `RightSidebar`(Skills/MCP) | `SkillManager` / `MCPManager` | 技能 / MCP |
| `PromptComposer.tsx` | `SlashCommandHandler` / `PromptOptimizer` | 输入与命令 |
| `UsageDashboard.tsx` | `AIChatHelper::buildUsageStatistics` / `TokenUsageTracker` | 用量统计 |
| `QuestionPanel.tsx` / `OutsideDirConfirmDialog.tsx` | `InteractionWaitManager` + 交互路由 | 交互确认 |
