# MVAIChat (STANDALONE_AI) + 依赖链 CMake 集成（独立拷贝自 MVisionFlow/MV，不反向修改原仓）
# 构建目标：MVUtilAI (SHARED) -> MarkdownRender (SHARED) + QZXing (SHARED) -> MVAIChat (SHARED)
cmake_minimum_required(VERSION 3.21)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS
    Core Gui Widgets Svg Xml SvgWidgets Concurrent
    Qml SerialPort Charts WebEngineWidgets WebChannel Network Sql
)

set(MVAI_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")

# ============================================================================
# 1. MVUtilAI (SHARED)
# ============================================================================
add_library(MVUtilAI SHARED
    ${MVAI_ROOT}/MVUtilAI/ICustomResourceManager.cpp
    ${MVAI_ROOT}/MVUtilAI/ICustomResourceManager.hpp
    ${MVAI_ROOT}/MVUtilAI/MVUtilAIGlobal.hpp
    ${MVAI_ROOT}/MVUtilAI/inputtextdialog.cpp
    ${MVAI_ROOT}/MVUtilAI/inputtextdialog.h
    ${MVAI_ROOT}/MVUtilAI/inputtextdialog.ui
    ${MVAI_ROOT}/MVUtil/Config.cpp
    ${MVAI_ROOT}/MVUtil/Config.hpp
    ${MVAI_ROOT}/MVUtil/SvgLoader.cpp
    ${MVAI_ROOT}/MVUtil/SvgLoader.hpp
    ${MVAI_ROOT}/MVUtil/SmilSvgAnim.cpp
    ${MVAI_ROOT}/MVUtil/SmilSvgAnim.hpp
    ${MVAI_ROOT}/MVUtil/MVMessageBox.cpp
    ${MVAI_ROOT}/MVUtil/MVMessageBox.h
    ${MVAI_ROOT}/MVUtil/closebutton.cpp
    ${MVAI_ROOT}/MVUtil/closebutton.h
    ${MVAI_ROOT}/MVUtil/shadowwidget.cpp
    ${MVAI_ROOT}/MVUtil/shadowwidget.h
    ${MVAI_ROOT}/MVUtil/switchbox.cpp
    ${MVAI_ROOT}/MVUtil/switchbox.h
    ${MVAI_ROOT}/MVUtil/Util.cpp
    ${MVAI_ROOT}/MVUtil/Util.hpp
    ${MVAI_ROOT}/MVUtil/logger.cpp
    ${MVAI_ROOT}/MVUtil/logger.h
    ${MVAI_ROOT}/MVUtil/mdialog.cpp
    ${MVAI_ROOT}/MVUtil/mdialog.h
    ${MVAI_ROOT}/MVUtil/mwindow.cpp
    ${MVAI_ROOT}/MVUtil/mwindow.h
    ${MVAI_ROOT}/MVUtil/mrundialog.cpp
    ${MVAI_ROOT}/MVUtil/mrundialog.h
    ${MVAI_ROOT}/MVUtil/mopengldialog.cpp
    ${MVAI_ROOT}/MVUtil/mopengldialog.h
    ${MVAI_ROOT}/MVUtil/titlebar.ui
)
set_target_properties(MVUtilAI PROPERTIES
    AUTOUIC_SEARCH_PATHS "${MVAI_ROOT}/MVUtilAI;${MVAI_ROOT}/MVUtil"
)
target_compile_definitions(MVUtilAI PRIVATE
    MVUTILAI_LIBRARY
    MVUTIL_LIBRARY
    QT_DEPRECATED_WARNINGS
)
target_include_directories(MVUtilAI
    PUBLIC
        ${MVAI_ROOT}/MVUtilAI
        ${MVAI_ROOT}/MVUtil
)
target_link_libraries(MVUtilAI
    PUBLIC
        Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Svg Qt6::Xml
        QWKWidgets QWKCore
)
if(MSVC)
    target_compile_options(MVUtilAI PRIVATE /bigobj /utf-8 /wd4828 /wd4100 /wd4267)
endif()

# ============================================================================
# 2. MarkdownRender (SHARED)
# ============================================================================
add_library(MarkdownRender SHARED
    ${MVAI_ROOT}/MarkdownRender/CustomWebView.cpp
    ${MVAI_ROOT}/MarkdownRender/CustomWebView.h
    ${MVAI_ROOT}/MarkdownRender/CustomWebPage.cpp
    ${MVAI_ROOT}/MarkdownRender/CustomWebPage.h
    ${MVAI_ROOT}/MarkdownRender/MarkdownRender.cpp
    ${MVAI_ROOT}/MarkdownRender/MarkdownRender.h
    ${MVAI_ROOT}/MarkdownRender/MarkdownView.cpp
    ${MVAI_ROOT}/MarkdownRender/MarkdownView.h
    ${MVAI_ROOT}/MarkdownRender/BackupManager.cpp
    ${MVAI_ROOT}/MarkdownRender/BackupManager.h
    ${MVAI_ROOT}/MarkdownRender/AIChatRender.cpp
    ${MVAI_ROOT}/MarkdownRender/AIChatRender.h
    ${MVAI_ROOT}/MarkdownRender/FileToolEngine.cpp
    ${MVAI_ROOT}/MarkdownRender/FileToolEngine.h
    ${MVAI_ROOT}/MarkdownRender/BackgroundCommandManager.cpp
    ${MVAI_ROOT}/MarkdownRender/BackgroundCommandManager.h
    ${MVAI_ROOT}/MarkdownRender/LocalFileSchemeHandler.cpp
    ${MVAI_ROOT}/MarkdownRender/LocalFileSchemeHandler.h
    ${MVAI_ROOT}/MarkdownRender/TextEncoding.cpp
    ${MVAI_ROOT}/MarkdownRender/TextEncoding.h
    ${MVAI_ROOT}/MarkdownRender/mddefines.h
    ${MVAI_ROOT}/MarkdownRender/IRemoteFileSystem.h
    ${MVAI_ROOT}/MarkdownRender/ScreenCoordMath.h
    ${MVAI_ROOT}/MarkdownRender/ProjectPathMath.h
    ${MVAI_ROOT}/MarkdownRender/ShellResolver.h
    ${MVAI_ROOT}/MarkdownRender/ProcessJob.h
    ${MVAI_ROOT}/MarkdownRender/RgBridge.h
    ${MVAI_ROOT}/MarkdownRender/markdown.qrc
)
target_compile_definitions(MarkdownRender PRIVATE
    MDLIB_LIBRARY
    MDFLIB_DLL
    QT_DEPRECATED_WARNINGS
)
target_include_directories(MarkdownRender
    PUBLIC
        ${MVAI_ROOT}/MarkdownRender
)
target_link_libraries(MarkdownRender
    PUBLIC
        Qt6::Core Qt6::Gui Qt6::Widgets Qt6::WebEngineWidgets Qt6::Network Qt6::Concurrent Qt6::WebChannel
    PRIVATE
        user32
)
if(MSVC)
    target_compile_options(MarkdownRender PRIVATE /bigobj /utf-8 /wd4828 /wd4100 /wd4267)
endif()

# ============================================================================
# 3. QZXing (SHARED, C++20 zxing-cpp 3.1.1)
# ============================================================================
file(GLOB_RECURSE ZXINGCPP_SOURCES
    "${MVAI_ROOT}/QZXing/zxing-cpp/core/src/*.cpp"
    "${MVAI_ROOT}/QZXing/zxing-cpp/core/src/*.c"
)
list(FILTER ZXINGCPP_SOURCES EXCLUDE REGEX "libzint/")
list(FILTER ZXINGCPP_SOURCES EXCLUDE REGEX "ZXingC\\.cpp$")
list(FILTER ZXINGCPP_SOURCES EXCLUDE REGEX "ZXingCpp\\.cpp$")
list(FILTER ZXINGCPP_SOURCES EXCLUDE REGEX "WriteBarcode\\.cpp$")

add_library(QZXing SHARED
    ${MVAI_ROOT}/QZXing/QZXing.cpp
    ${MVAI_ROOT}/QZXing/QZXing.h
    ${MVAI_ROOT}/QZXing/QZXing_global.h
    ${MVAI_ROOT}/QZXing/ImageHandler.cpp
    ${MVAI_ROOT}/QZXing/ImageHandler.h
    ${ZXINGCPP_SOURCES}
)
set_target_properties(QZXing PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(QZXing PRIVATE
    QZXING_LIBRARY
    ENABLE_ENCODER_GENERIC
    ENABLE_ENCODER_QR_CODE
    ZXING_INTERNAL
    _CRT_SECURE_NO_WARNINGS
    _CRT_NONSTDC_NO_WARNINGS
    _SCL_SECURE_NO_WARNINGS
    NOMINMAX
)
target_include_directories(QZXing
    PUBLIC
        ${MVAI_ROOT}/QZXing
    PRIVATE
        ${MVAI_ROOT}/QZXing/zxing-cpp/core/src
)
target_link_libraries(QZXing PUBLIC Qt6::Core Qt6::Gui)
if(MSVC)
    target_compile_options(QZXing PRIVATE /bigobj /utf-8 /Zc:__cplusplus /wd4244 /wd4267 /wd4800 /wd4996 /wd4101)
endif()

# ============================================================================
# 4. MVAIChat (SHARED, STANDALONE_AI)
# ============================================================================
set(TREESITTER_DIR "${MVAI_ROOT}/MVAIChat/tree-sitter")

add_library(MVAIChat SHARED
    ${MVAI_ROOT}/MVAIChat/AIChatHelper.cpp
    ${MVAI_ROOT}/MVAIChat/MessageCanonical.cpp
    ${MVAI_ROOT}/MVAIChat/FlowSourceTools.cpp
    ${MVAI_ROOT}/MVAIChat/AIChatDialog.cpp
    ${MVAI_ROOT}/MVAIChat/MVAIChatEmbed.cpp
    ${MVAI_ROOT}/MVAIChat/AIChatDialogUiBinder.cpp
    ${MVAI_ROOT}/MVAIChat/FlickerBridge.cpp
    ${MVAI_ROOT}/MVAIChat/AIChatLoadingOverlay.cpp
    ${MVAI_ROOT}/MVAIChat/AIChatManager.cpp
    ${MVAI_ROOT}/MVAIChat/AIChatStreamController.cpp
    ${MVAI_ROOT}/MVAIChat/ChatSession.cpp
    ${MVAI_ROOT}/MVAIChat/ChatDb.cpp
    ${MVAI_ROOT}/MVAIChat/ChatSessionRegistry.cpp
    ${MVAI_ROOT}/MVAIChat/ProjectContainer.cpp
    ${MVAI_ROOT}/MVAIChat/ProjectRegistry.cpp
    ${MVAI_ROOT}/MVAIChat/BashArity.cpp
    ${MVAI_ROOT}/MVAIChat/BashAstParser.cpp
    ${MVAI_ROOT}/MVAIChat/BashPermissionEvaluator.cpp
    ${TREESITTER_DIR}/tree-sitter-master/lib/src/lib.c
    ${TREESITTER_DIR}/tree-sitter-bash-master/src/parser.c
    ${TREESITTER_DIR}/tree-sitter-bash-master/src/scanner.c
    ${MVAI_ROOT}/MVAIChat/AIConfigManager.cpp
    ${MVAI_ROOT}/MVAIChat/AgentRegistry.cpp
    ${MVAI_ROOT}/MVAIChat/EmbeddedSearchBranch.cpp
    ${MVAI_ROOT}/MVAIChat/AIStreamProcessor.cpp
    ${MVAI_ROOT}/MVAIChat/ContextBudget.cpp
    ${MVAI_ROOT}/MVAIChat/AnthropicProvider.cpp
    ${MVAI_ROOT}/MVAIChat/AsyncToolWorker.cpp
    ${MVAI_ROOT}/MVAIChat/CompactionManager.cpp
    ${MVAI_ROOT}/MVAIChat/ComputerUseIndicator.cpp
    ${MVAI_ROOT}/MVAIChat/ConcurrentSubagentGroup.cpp
    ${MVAI_ROOT}/MVAIChat/ConPtyProcess.cpp
    ${MVAI_ROOT}/MVAIChat/FileManagerPanel.cpp
    ${MVAI_ROOT}/MVAIChat/FileSnapshotManager.cpp
    ${MVAI_ROOT}/MVAIChat/ExecutionStrategyRegistry.cpp
    ${MVAI_ROOT}/MVAIChat/FileChangeTracker.cpp
    ${MVAI_ROOT}/MVAIChat/GitCheckpointService.cpp
    ${MVAI_ROOT}/MVAIChat/GitManager.cpp
    ${MVAI_ROOT}/MVAIChat/FileSelectPopup.cpp
    ${MVAI_ROOT}/MVAIChat/FileTreeFilter.cpp
    ${MVAI_ROOT}/MVAIChat/InteractionWaitManager.cpp
    ${MVAI_ROOT}/MVAIChat/OpenAIProvider.cpp
    ${MVAI_ROOT}/MVAIChat/OpenAIResponsesProvider.cpp
    ${MVAI_ROOT}/MVAIChat/PartialJsonParser.cpp
    ${MVAI_ROOT}/MVAIChat/PermissionEngine.cpp
    ${MVAI_ROOT}/MVAIChat/ProjectContext.cpp
    ${MVAI_ROOT}/MVAIChat/PromptComposer.cpp
    ${MVAI_ROOT}/MVAIChat/PromptOptimizer.cpp
    ${MVAI_ROOT}/MVAIChat/AIChatTitleGenerator.cpp
    ${MVAI_ROOT}/MVAIChat/AIChatSuggestionGenerator.cpp
    ${MVAI_ROOT}/MVAIChat/MemoryMaintainer.cpp
    ${MVAI_ROOT}/MVAIChat/MemoryToolEngine.cpp
    ${MVAI_ROOT}/MVAIChat/NotificationHub.cpp
    ${MVAI_ROOT}/MVAIChat/SlashCommandHandler.cpp
    ${MVAI_ROOT}/MVAIChat/SpecWorkflowController.cpp
    ${MVAI_ROOT}/MVAIChat/GoalModeController.cpp
    ${MVAI_ROOT}/MVAIChat/GoalEvaluator.cpp
    ${MVAI_ROOT}/MVAIChat/SSEStreamClient.cpp
    ${MVAI_ROOT}/MVAIChat/SkillManager.cpp
    ${MVAI_ROOT}/MVAIChat/MacroRecorder.cpp
    ${MVAI_ROOT}/MVAIChat/SkillSummarizer.cpp
    ${MVAI_ROOT}/MVAIChat/HookManager.cpp
    ${MVAI_ROOT}/MVAIChat/MCPManager.cpp
    ${MVAI_ROOT}/MVAIChat/MCPNodeBridge.cpp
    ${MVAI_ROOT}/MVAIChat/SubagentSession.cpp
    ${MVAI_ROOT}/MVAIChat/TerminalManager.cpp
    ${MVAI_ROOT}/MVAIChat/TodoListModel.cpp
    ${MVAI_ROOT}/MVAIChat/TokenOptConfig.cpp
    ${MVAI_ROOT}/MVAIChat/TokenOptimizer.cpp
    ${MVAI_ROOT}/MVAIChat/TokenUsageTracker.cpp
    ${MVAI_ROOT}/MVAIChat/ToolExecutionDispatcher.cpp
    ${MVAI_ROOT}/MVAIChat/ToolResultCollector.cpp
    ${MVAI_ROOT}/MVAIChat/ToolStream.cpp
    ${MVAI_ROOT}/MVAIChat/WechatBridge.cpp
    ${MVAI_ROOT}/MVAIChat/WechatController.cpp
    ${MVAI_ROOT}/MVAIChat/ScheduledTaskManager.cpp
    ${MVAI_ROOT}/MVAIChat/UserManager.cpp
    ${MVAI_ROOT}/MVAIChat/UpdateChecker.cpp
    ${MVAI_ROOT}/MVAIChat/AuxChatBridge.cpp
    ${MVAI_ROOT}/MVAIChat/WorkspaceBridge.cpp
    ${MVAI_ROOT}/MVAIChat/WorkspaceFileOps.cpp
    ${MVAI_ROOT}/MVAIChat/WorkspaceFsUtil.cpp
    ${MVAI_ROOT}/MVAIChat/SessionContextReader.cpp
    ${MVAI_ROOT}/MVAIChat/BotRegistry.cpp
    ${MVAI_ROOT}/MVAIChat/BotMessageRouter.cpp
    ${MVAI_ROOT}/MVAIChat/BackgroundTaskWatcher.cpp
    ${MVAI_ROOT}/MVAIChat/GroupChatController.cpp
    ${MVAI_ROOT}/MVAIChat/SecretStore.cpp
    ${MVAI_ROOT}/MVAIChat/Remote/SshProfile.cpp
    ${MVAI_ROOT}/MVAIChat/Remote/SshKnownHosts.cpp
    ${MVAI_ROOT}/MVAIChat/Remote/SshClient.cpp
    ${MVAI_ROOT}/MVAIChat/Remote/RemoteFileSystem.cpp
    ${MVAI_ROOT}/MVAIChat/Remote/SshProjectManager.cpp
    ${MVAI_ROOT}/FlowCLI/catalog.cpp
    ${MVAI_ROOT}/FlowCLI/compiler.cpp
    ${MVAI_ROOT}/FlowCLI/flowsrcparser.cpp
    ${MVAI_ROOT}/MVAIChat/MVAIChat.qrc
    # Headers with Q_OBJECT for AUTOMOC
    ${MVAI_ROOT}/MVAIChat/AIChatDialog.h
    ${MVAI_ROOT}/MVAIChat/MVAIChatEmbed.h
    ${MVAI_ROOT}/MVAIChat/IHostToolEngine.h
    ${MVAI_ROOT}/MVAIChat/AIChatLoadingOverlay.h
    ${MVAI_ROOT}/MVAIChat/AIChatManager.h
    ${MVAI_ROOT}/MVAIChat/AIChatStreamController.h
    ${MVAI_ROOT}/MVAIChat/AIConfigManager.h
    ${MVAI_ROOT}/MVAIChat/AIProvider.h
    ${MVAI_ROOT}/MVAIChat/AIStreamProcessor.h
    ${MVAI_ROOT}/MVAIChat/AgentRegistry.h
    ${MVAI_ROOT}/MVAIChat/AnthropicProvider.h
    ${MVAI_ROOT}/MVAIChat/AsyncToolWorker.h
    ${MVAI_ROOT}/MVAIChat/AuxChatBridge.h
    ${MVAI_ROOT}/MVAIChat/BackgroundTaskWatcher.h
    ${MVAI_ROOT}/MVAIChat/BotMessageRouter.h
    ${MVAI_ROOT}/MVAIChat/BotRegistry.h
    ${MVAI_ROOT}/MVAIChat/ChatHistory.h
    ${MVAI_ROOT}/MVAIChat/ChatSession.h
    ${MVAI_ROOT}/MVAIChat/ChatSessionRegistry.h
    ${MVAI_ROOT}/MVAIChat/CompactionManager.h
    ${MVAI_ROOT}/MVAIChat/ComputerUseIndicator.h
    ${MVAI_ROOT}/MVAIChat/ConcurrentSubagentGroup.h
    ${MVAI_ROOT}/MVAIChat/ConPtyProcess.h
    ${MVAI_ROOT}/MVAIChat/ExecutionStrategyRegistry.h
    ${MVAI_ROOT}/MVAIChat/FileChangeTracker.h
    ${MVAI_ROOT}/MVAIChat/FileManagerPanel.h
    ${MVAI_ROOT}/MVAIChat/FileSelectPopup.h
    ${MVAI_ROOT}/MVAIChat/FileSnapshotManager.h
    ${MVAI_ROOT}/MVAIChat/FileTreeFilter.h
    ${MVAI_ROOT}/MVAIChat/FlickerBridge.h
    ${MVAI_ROOT}/MVAIChat/GitCheckpointService.h
    ${MVAI_ROOT}/MVAIChat/GitManager.h
    ${MVAI_ROOT}/MVAIChat/GoalEvaluator.h
    ${MVAI_ROOT}/MVAIChat/GoalModeController.h
    ${MVAI_ROOT}/MVAIChat/GroupChatController.h
    ${MVAI_ROOT}/MVAIChat/HookManager.h
    ${MVAI_ROOT}/MVAIChat/InteractionWaitManager.h
    ${MVAI_ROOT}/MVAIChat/MCPManager.h
    ${MVAI_ROOT}/MVAIChat/MCPNodeBridge.h
    ${MVAI_ROOT}/MVAIChat/MacroRecorder.h
    ${MVAI_ROOT}/MVAIChat/MemoryMaintainer.h
    ${MVAI_ROOT}/MVAIChat/NotificationHub.h
    ${MVAI_ROOT}/MVAIChat/OpenAIProvider.h
    ${MVAI_ROOT}/MVAIChat/OpenAIResponsesProvider.h
    ${MVAI_ROOT}/MVAIChat/ProjectContainer.h
    ${MVAI_ROOT}/MVAIChat/ProjectContext.h
    ${MVAI_ROOT}/MVAIChat/ProjectRegistry.h
    ${MVAI_ROOT}/MVAIChat/PromptComposer.h
    ${MVAI_ROOT}/MVAIChat/PromptOptimizer.h
    ${MVAI_ROOT}/MVAIChat/AIChatTitleGenerator.h
    ${MVAI_ROOT}/MVAIChat/AIChatSuggestionGenerator.h
    ${MVAI_ROOT}/MVAIChat/ScheduledTaskManager.h
    ${MVAI_ROOT}/MVAIChat/SkillManager.h
    ${MVAI_ROOT}/MVAIChat/SkillSummarizer.h
    ${MVAI_ROOT}/MVAIChat/SlashCommandHandler.h
    ${MVAI_ROOT}/MVAIChat/SpecWorkflowController.h
    ${MVAI_ROOT}/MVAIChat/SSEStreamClient.h
    ${MVAI_ROOT}/MVAIChat/SubagentSession.h
    ${MVAI_ROOT}/MVAIChat/TerminalManager.h
    ${MVAI_ROOT}/MVAIChat/TodoListModel.h
    ${MVAI_ROOT}/MVAIChat/TokenOptConfig.h
    ${MVAI_ROOT}/MVAIChat/TokenOptimizer.h
    ${MVAI_ROOT}/MVAIChat/TokenUsageTracker.h
    ${MVAI_ROOT}/MVAIChat/ToolExecutionDispatcher.h
    ${MVAI_ROOT}/MVAIChat/ToolStream.h
    ${MVAI_ROOT}/MVAIChat/UpdateChecker.h
    ${MVAI_ROOT}/MVAIChat/UserManager.h
    ${MVAI_ROOT}/MVAIChat/WechatBridge.h
    ${MVAI_ROOT}/MVAIChat/WechatController.h
    ${MVAI_ROOT}/MVAIChat/WorkspaceBridge.h
    ${MVAI_ROOT}/MVAIChat/Remote/RemoteFileSystem.h
    ${MVAI_ROOT}/MVAIChat/Remote/SshClient.h
    ${MVAI_ROOT}/MVAIChat/Remote/SshProjectManager.h
)

target_compile_definitions(MVAIChat
    PRIVATE
        MVAICHAT_LIBRARY
        ENABLE_ENCODER_GENERIC
        QT_DEPRECATED_WARNINGS
        LIBSSH2_API=
        MV_HAVE_LIBSSH2_BANNER
    PUBLIC
        STANDALONE_AI
)

target_include_directories(MVAIChat
    PUBLIC
        ${MVAI_ROOT}/MVAIChat
    PRIVATE
        ${TREESITTER_DIR}/tree-sitter-master/lib/include
        ${TREESITTER_DIR}/tree-sitter-master/lib/src
        ${TREESITTER_DIR}/tree-sitter-bash-master/bindings/c
        ${MVAI_ROOT}/FlowCLI
        ${MVAI_ROOT}/third_party/libssh2/include
)

target_link_libraries(MVAIChat
    PRIVATE
        MVUtilAI
        MarkdownRender
        QZXing
        Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Svg Qt6::Xml Qt6::SvgWidgets
        Qt6::Concurrent Qt6::Qml Qt6::SerialPort Qt6::Charts
        Qt6::WebEngineWidgets Qt6::WebChannel Qt6::Network Qt6::Sql
        $<$<CONFIG:Debug>:${MVAI_ROOT}/third_party/libssh2/lib/debug/libssh2.lib>
        $<$<NOT:$<CONFIG:Debug>>:${MVAI_ROOT}/third_party/libssh2/lib/release/libssh2.lib>
        bcrypt crypt32 ws2_32
)

if(MSVC)
    target_compile_options(MVAIChat PRIVATE /bigobj /utf-8 /wd4828 /wd4100 /wd4267)
endif()
