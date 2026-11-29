# plctools：PLC AI 工具核心库（纯 C++17，无 Qt）+ ladderCli + ladderMcp（标准 stdio MCP Server）
add_library(plctools STATIC
    src/PlcToolEngine.cpp
    include/ladderapp/plctools/PlcToolEngine.hpp
)
target_include_directories(plctools PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(plctools PUBLIC
    common
    stengine
    ieccore
    irvm
    runtimecore
)
if(MSVC)
    target_compile_options(plctools PRIVATE /utf-8 /bigobj)
endif()

# 独立 CLI 工具：供终端/脚本/外部代理直接调用
add_executable(ladderCli
    src/ladder_cli_main.cpp
)
target_link_libraries(ladderCli PRIVATE plctools)
if(MSVC)
    target_compile_options(ladderCli PRIVATE /utf-8)
endif()
add_custom_command(TARGET ladderCli POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:ethercatlib>
        $<TARGET_FILE_DIR:ladderCli>
)

# 独立 stdio MCP Server：供 MVisionAIAgent / Claude Code / Cursor / Gemini CLI 等调用
add_executable(ladderMcp
    src/ladder_mcp_main.cpp
)
target_link_libraries(ladderMcp PRIVATE plctools)
if(MSVC)
    target_compile_options(ladderMcp PRIVATE /utf-8)
endif()
add_custom_command(TARGET ladderMcp POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:ethercatlib>
        $<TARGET_FILE_DIR:ladderMcp>
)
