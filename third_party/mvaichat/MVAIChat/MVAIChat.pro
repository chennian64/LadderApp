include(../MVCommon.pri)
QT += core gui widgets svg xml svgwidgets concurrent qml serialport charts webenginewidgets webchannel network sql
TEMPLATE = lib
greaterThan(QT_MAJOR_VERSION, 4): QT += widgets
CONFIG += c++17
DEFINES += QT_DEPRECATED_WARNINGS
DEFINES += MVAICHAT_LIBRARY
DEFINES += ENABLE_ENCODER_GENERIC
DEFINES += STANDALONE_AI
# Perf probes ([GUI-stall] sampler + UpdateRequest probe): enabled 2026-09-28 to get
# function-level stacks for the 0.5~2.0s GUI stalls that only had a duration before
# (perf_probe.log's guiStall lines carry no stack). Logs land in
# AppLocalData/stall_stack.log.
# NOTE: unlike MarkdownRender.pro's switch, the sampler members here live INSIDE the
# #ifdef (AIChatDialog.h) -- toggling it changes sizeof(AIChatDialog), so every consumer
# of this lib must be rebuilt. Turn it off again once the stalls are attributed.
# 2026-09-28 调试结束，探针关闭（重开 = 去掉下一行注释并全量重编 MarkdownRender+MVAIChat）
# 2026-10-30 重新打开：对话程序卡顿复现分析（宿主 = 独立 MVisionAIAgent）。
#   关闭 = 同时注释掉本行与 ../MVisionAIAgent/MVisionAIAgent.pro 的同名开关，
#   然后 clean 重编 MarkdownRender / MVAIChat / MVISIONAIAgent（sizeof 会变）。
#   ⚠ 两个 .pro 必须同进同退：宿主是**栈上** AIChatDialog，宏不一致 = 栈越界。
# 2026-10-30 晚 收工关闭：启动 7s 与运行期卡顿已全部归因（无运行期停顿，仅剩
#   Chromium 初始化的固定开销），探针使命完成。重开 = 去掉下一行注释并按上面第 19-21
#   行的顺序重编三件套。
# 2026-11-02 重新打开：对话仍然卡（宿主 = 独立 MVisionAIAgent），要 stall_stack.log /
#   hot_stack.log 的函数级栈。关闭 = 同时注释掉本行与 ../MVisionAIAgent/MVisionAIAgent.pro
#   的同名开关，然后 clean 重编 MarkdownRender / MVAIChat / MVisionAIAgent。
# 2026-11-02 收工关闭（本轮定位到 GitCheckpointService 同步 git + 前端隐藏视图重渲染）。
#   ⚠ 重开前先看 ../MVisionFlow/MVisionFlow.pro：那里也有 new AIChatDialog()，
#   但从未定义过本宏 —— 打开探针时 MVisionFlow 会按小 sizeof 分配、被 ctor 写出界，
#   必须同步给它加 DEFINES += MV_PERF_PROBE，否则堆越界。
# 2026-11-05 重新打开：对话卡顿复现（只重编独立 Agent 链：MarkdownRender/MVAIChat/
#   MVisionAIAgent）。MVisionFlow/MVToolBase 未同步，禁止把本产物混入它们的安装目录。
# 2026-11-05 收工关闭（与 MVisionAIAgent/MarkdownRender 同批重编三件套）。
# 2026-11-11 重新打开：多子代理并发卡顿复现。MVisionFlow / MVToolBase 本次已同步打开
#   （两处都有 new AIChatDialog()），故产物可混入它们的安装目录。
# 2026-11-11 收工关闭（五个工程同批：MVAIChat / MarkdownRender / MVisionAIAgent /
#   MVisionFlow / MVToolBase）。卡顿根因定位在进程外：IFEO 的 gflags UST
#   （GlobalFlag=0x1000，每次堆分配记调用栈），删掉后停顿全部消失，与本代码无关。
#   重开时五处必须同时取消注释，否则 sizeof(AIChatDialog) 不一致 = 堆/栈越界。
#DEFINES += MV_PERF_PROBE

contains(DEFINES,CUSTOM_USER){
}else{
    QMAKE_TARGET_PRODUCT = "MVAIChat"
    QMAKE_TARGET_COMPANY = "Suzhou YunJue"
    QMAKE_TARGET_DESCRIPTION = "MV AI Chat Library (standalone AI agent)"
}
QMAKE_TARGET_COPYRIGHT = "Copyright(C) 2026"
CONFIG += unversioned_libname
CONFIG += skip_target_version_ext

RESOURCES += MVAIChat.qrc

# i18n：参照其他模块（MVisionFlow.pro 等）惯例，cn.ts 由 lupdate 生成、lrelease 编译为 cn.qm
TRANSLATIONS += cn.ts

# Tree-sitter integration
TREESITTER_DIR = $$PWD/tree-sitter
INCLUDEPATH += $$TREESITTER_DIR/tree-sitter-master/lib/include
INCLUDEPATH += $$TREESITTER_DIR/tree-sitter-master/lib/src
INCLUDEPATH += $$TREESITTER_DIR/tree-sitter-bash-master/bindings/c

win32:msvc {
    QMAKE_CXXFLAGS += /bigobj
    QMAKE_CFLAGS += /bigobj
    # Perf-probe build config: dbghelp for stack-walking, PDB symbols for
    # function-level stacks. Controlled by the same MV_PERF_PROBE switch as
    # the #ifdef'd probe code (uncomment DEFINES += MV_PERF_PROBE above).
    contains(DEFINES, MV_PERF_PROBE) {
        LIBS += -ldbghelp
        # 停顿日志里的 rss/commit（GetProcessMemoryInfo）：SDK 默认 PSAPI_VERSION=2，
        # 该符号其实转发到 kernel32，显式链接只是防止旧 SDK 下缺符号。
        win32: LIBS += -lpsapi
        QMAKE_CXXFLAGS_RELEASE += /Zi /FS
        QMAKE_LFLAGS_RELEASE += /DEBUG
    }
}else{
    QMAKE_CXXFLAGS_RELEASE += -O3
}

INCLUDEPATH += $${LIB_DIR}MVUtilAI
DEPENDPATH += $${LIB_DIR}MVUtilAI

INCLUDEPATH += $${LIB_DIR}MVUtil
DEPENDPATH += $${LIB_DIR}MVUtil

INCLUDEPATH += $${LIB_DIR}MarkdownRender
DEPENDPATH += $${LIB_DIR}MarkdownRender

INCLUDEPATH += $${LIB_DIR}QZXing
DEPENDPATH += $${LIB_DIR}QZXing

# SSH 远程工程：vendored libssh2（WinCNG 后端，静态库，不引入 OpenSSL DLL）
# 生成物不在 git 里，缺失时先跑 MV/third_party/build_libssh2.ps1
include($${LIB_DIR}third_party/libssh2.pri)

# .flowsrc <-> .flow 编译器（只依赖 QtCore），与 flowc.exe 共用同一份实现
include($${LIB_DIR}FlowCLI/flowcli.pri)

LIBS += -L$${DESTDIR} -lMVUtilAI
LIBS += -L$${DESTDIR} -lMarkdownRender
LIBS += -L$${DESTDIR} -lQZXing

SOURCES += \
    AIChatHelper.cpp \
    MessageCanonical.cpp \
    FlowSourceTools.cpp \
    AIChatDialog.cpp \
    AIChatDialogUiBinder.cpp \
    FlickerBridge.cpp \
    AIChatLoadingOverlay.cpp \
    AIChatManager.cpp \
    AIChatStreamController.cpp \
    ChatSession.cpp \
    ChatDb.cpp \
    ChatSessionRegistry.cpp \
    ProjectContainer.cpp \
    ProjectRegistry.cpp \
    BashArity.cpp \
    BashAstParser.cpp \
    BashPermissionEvaluator.cpp \
    $$TREESITTER_DIR/tree-sitter-master/lib/src/lib.c \
    $$TREESITTER_DIR/tree-sitter-bash-master/src/parser.c \
    $$TREESITTER_DIR/tree-sitter-bash-master/src/scanner.c \
    AIConfigManager.cpp \
    AgentRegistry.cpp \
    EmbeddedSearchBranch.cpp \
    AIStreamProcessor.cpp \
    ContextBudget.cpp \
    AnthropicProvider.cpp \
    AsyncToolWorker.cpp \
    CompactionManager.cpp \
    ComputerUseIndicator.cpp \
    ConcurrentSubagentGroup.cpp \
    ConPtyProcess.cpp \
    FileManagerPanel.cpp \
    FileSnapshotManager.cpp \
    ExecutionStrategyRegistry.cpp \
    FileChangeTracker.cpp \
    GitCheckpointService.cpp \
    GitManager.cpp \
    FileSelectPopup.cpp \
    FileTreeFilter.cpp \
    InteractionWaitManager.cpp \
    OpenAIProvider.cpp \
    OpenAIResponsesProvider.cpp \
    PartialJsonParser.cpp \
    PermissionEngine.cpp \
    ProjectContext.cpp \
    PromptComposer.cpp \
    PromptOptimizer.cpp \
    AIChatTitleGenerator.cpp \
    AIChatSuggestionGenerator.cpp \
    MemoryMaintainer.cpp \
    MemoryToolEngine.cpp \
    NotificationHub.cpp \
    SlashCommandHandler.cpp \
    SpecWorkflowController.cpp \
    GoalModeController.cpp \
    GoalEvaluator.cpp \
    SSEStreamClient.cpp \
    SkillManager.cpp \
    MacroRecorder.cpp \
    SkillSummarizer.cpp \
    HookManager.cpp \
    MCPManager.cpp \
    MCPNodeBridge.cpp \
    SubagentSession.cpp \
    TerminalManager.cpp \
    TodoListModel.cpp \
    TokenOptConfig.cpp \
    TokenOptimizer.cpp \
    TokenUsageTracker.cpp \
    ToolExecutionDispatcher.cpp \
    ToolResultCollector.cpp \
    ToolStream.cpp \
    WechatBridge.cpp \
    WechatController.cpp \
    ScheduledTaskManager.cpp \
    UserManager.cpp \
    UpdateChecker.cpp \
    AuxChatBridge.cpp \
    WorkspaceBridge.cpp \
    WorkspaceFileOps.cpp \
    WorkspaceFsUtil.cpp \
    SessionContextReader.cpp \
    BotRegistry.cpp \
    BotMessageRouter.cpp \
    BackgroundTaskWatcher.cpp \
    GroupChatController.cpp \
    SecretStore.cpp

# 远程工程（SSH/SFTP）连接层：单列一组，与本地实现解耦
SOURCES += \
    Remote/SshProfile.cpp \
    Remote/SshKnownHosts.cpp \
    Remote/SshClient.cpp \
    Remote/RemoteFileSystem.cpp \
    Remote/SshProjectManager.cpp

HEADERS += \
    $$PWD/../MarkdownRender/ShellResolver.h \
    AIChatHelper.h \
    MessageCanonical.h \
    FlowSourceTools.h \
    ContextBudget.h \
    AgentDef.h \
    BashArity.h \
    BashAstParser.h \
    BashPermissionEvaluator.h \
    AgentRegistry.h \
    EmbeddedSearchBranch.h \
    AIChatDialog.h \
    FlickerBridge.h \
    FlickerProbe.h \
    FlickerProbeCxx.h \
    AIChatLoadingOverlay.h \
    AIChatManager.h \
    AIChatStreamController.h \
    ChatSession.h \
    ChatSessionRegistry.h \
    ProjectContainer.h \
    ProjectRegistry.h \
    AIConfigManager.h \
    AIProvider.h \
    AIStreamProcessor.h \
    AnthropicProvider.h \
    AsyncToolWorker.h \
    ChatHistory.h \
    ChatDb.h \
    CompactionManager.h \
    CompactionPoint.h \
    CompactionTypes.h \
    ComputerUseIndicator.h \
    ConcurrentSubagentGroup.h \
    ConPtyProcess.h \
    ExecutionStrategyRegistry.h \
    FileChangeEntry.h \
    FileChangeTracker.h \
    GitCheckpointService.h \
    GitManager.h \
    FileManagerPanel.h \
    FileSelectPopup.h \
    FileSnapshotManager.h \
    FileTreeFilter.h \
    InteractionWaitManager.h \
    MVAIChat_global.h \
    OpenAIProvider.h \
    OpenAIResponsesProvider.h \
    PartialJsonParser.h \
    PermissionEngine.h \
    ProjectContext.h \
    PromptComposer.h \
    PromptOptimizer.h \
    AIChatTitleGenerator.h \
    AIChatSuggestionGenerator.h \
    MemoryMaintainer.h \
    MemoryToolEngine.h \
    NotificationHub.h \
    SlashCommandHandler.h \
    SpecWorkflowController.h \
    GoalModeController.h \
    GoalEvaluator.h \
    SSEStreamClient.h \
    SkillDef.h \
    SkillManager.h \
    MacroRecorder.h \
    SkillSummarizer.h \
    HookManager.h \
    MCPDef.h \
    MCPManager.h \
    MCPNodeBridge.h \
    SubagentSession.h \
    TerminalManager.h \
    TodoListModel.h \
    TokenOptConfig.h \
    TokenOptimizer.h \
    TokenUsageTracker.h \
    ToolExecutionDispatcher.h \
    ToolExecutionTypes.h \
    ToolResultCollector.h \
    ToolStream.h \
    WechatBridge.h \
    WechatController.h \
    ScheduledTaskManager.h \
    UserManager.h \
    UpdateChecker.h \
    AuxChatBridge.h \
    WorkspaceBridge.h \
    WorkspaceFileOps.h \
    WorkspaceFsUtil.h \
    SessionContextReader.h \
    BotDef.h \
    BotRegistry.h \
    BotMessageRouter.h \
    BackgroundTaskWatcher.h \
    GroupChatController.h \
    SecretStore.h \
    UserDataRoot.h

HEADERS += \
    Remote/SshProfile.h \
    Remote/SshKnownHosts.h \
    Remote/SshClient.h \
    Remote/RemoteFileSystem.h \
    Remote/SshProjectManager.h

# Unix 下 forkpty() 需要链接 libutil（Linux glibc）；
# macOS/BSD 的 forkpty 在 libSystem 内置，-lutil 在那里是 no-op 或不必要，
# 但 qmake 在 macOS 上会忽略不存在的库，加上无副作用。
unix:!macx: LIBS += -lutil

qnx: target.path = /tmp/${TARGET}/bin
else: unix:!android: target.path = /opt/${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
