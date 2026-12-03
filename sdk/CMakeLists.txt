# LadderApp SDK (Phase 1-3: Runtime, Client, UI Host & C ABI)

set(LADDER_SDK_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include")

# 1) Pure C++ Runtime C ABI DLL (zero Qt)
add_library(plc_runtime_c SHARED
    runtime_c/plc_runtime_c.cpp
)
set_target_properties(plc_runtime_c PROPERTIES
    AUTOMOC OFF AUTORCC OFF AUTOUIC OFF
)
target_include_directories(plc_runtime_c
    PUBLIC ${LADDER_SDK_INCLUDE_DIR}
)
target_link_libraries(plc_runtime_c PRIVATE runtimecore)
if(MSVC)
    target_compile_options(plc_runtime_c PRIVATE /utf-8 /bigobj)
endif()
add_custom_command(TARGET plc_runtime_c POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:ethercatlib>
        $<TARGET_FILE_DIR:plc_runtime_c>
)

# 2) Pure C++ Remote LA1 Client C ABI DLL (zero Qt, Winsock only)
add_library(plc_client_c SHARED
    client_c/plc_client_c.cpp
    ${PROJECT_SOURCE_DIR}/runtime/NetSock.cpp
)
set_target_properties(plc_client_c PROPERTIES
    AUTOMOC OFF AUTORCC OFF AUTOUIC OFF
)
target_include_directories(plc_client_c
    PUBLIC ${LADDER_SDK_INCLUDE_DIR}
    PRIVATE ${PROJECT_SOURCE_DIR}/runtime
)
target_link_libraries(plc_client_c PRIVATE common ws2_32)
if(MSVC)
    target_compile_options(plc_client_c PRIVATE /utf-8)
endif()

# 3) Isolated Qt6 UI Host Executable (child process for plc_ui_c.dll)
add_executable(ladderEditorHost WIN32
    ui_host/main.cpp
)
target_link_libraries(ladderEditorHost PRIVATE editorcore)
target_link_options(ladderEditorHost PRIVATE "/STACK:16777216")
if(MSVC)
    target_compile_options(ladderEditorHost PRIVATE /utf-8 /bigobj)
endif()
add_custom_command(TARGET ladderEditorHost POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:ladder> $<TARGET_FILE_DIR:ladderEditorHost>
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:ethercatlib> $<TARGET_FILE_DIR:ladderEditorHost>
)
if(LADDER_ENABLE_AI)
    add_custom_command(TARGET ladderEditorHost POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:MVAIChat> $<TARGET_FILE_DIR:ladderEditorHost>
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:MVUtilAI> $<TARGET_FILE_DIR:ladderEditorHost>
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:MarkdownRender> $<TARGET_FILE_DIR:ladderEditorHost>
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:QZXing> $<TARGET_FILE_DIR:ladderEditorHost>
    )
endif()
find_program(SDK_WINDEPLOYQT_EXE windeployqt
    HINTS "${Qt6_DIR}/../../../bin"
)
if(SDK_WINDEPLOYQT_EXE)
    add_custom_command(TARGET ladderEditorHost POST_BUILD
        COMMAND powershell -NoProfile -Command "& '${SDK_WINDEPLOYQT_EXE}' --no-translations --no-system-d3d-compiler --no-opengl-sw --no-quick-import '$<TARGET_FILE:ladderEditorHost>'; exit 0"
    )
endif()

# 4) Pure Win32 UI C ABI Proxy DLL (zero Qt — usable by .NET, MFC, Qt5, etc.)
add_library(plc_ui_c SHARED
    ui_c/plc_ui_c.cpp
)
set_target_properties(plc_ui_c PROPERTIES
    AUTOMOC OFF AUTORCC OFF AUTOUIC OFF
)
target_include_directories(plc_ui_c
    PUBLIC ${LADDER_SDK_INCLUDE_DIR}
    PRIVATE ${PROJECT_SOURCE_DIR}/third_party
)
add_dependencies(plc_ui_c ladderEditorHost)
if(MSVC)
    target_compile_options(plc_ui_c PRIVATE /utf-8)
endif()

# 5) Optional Same-Version Qt6 In-Process UI C ABI DLL
add_library(plc_ui_qt6_c SHARED
    ui_qt6_c/plc_ui_qt6_c.cpp
)
target_include_directories(plc_ui_qt6_c
    PUBLIC ${LADDER_SDK_INCLUDE_DIR}
)
target_link_libraries(plc_ui_qt6_c PRIVATE editorcore)
if(MSVC)
    target_compile_options(plc_ui_qt6_c PRIVATE /utf-8 /bigobj)
endif()

# 5b) Phase 4 Qt6 Host Sample App (demonstrates Runtime + In-Process Qt6 Tabs + Owned Popup)
add_executable(plc_qt_demo WIN32
    samples/qt_demo/main.cpp
)
target_include_directories(plc_qt_demo PRIVATE
    ${LADDER_SDK_INCLUDE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/bindings/cpp
)
target_link_libraries(plc_qt_demo PRIVATE
    plc_runtime_c
    plc_client_c
    plc_ui_c
    plc_ui_qt6_c
    Qt6::Widgets
)
target_link_options(plc_qt_demo PRIVATE "/STACK:16777216")
if(MSVC)
    target_compile_options(plc_qt_demo PRIVATE /utf-8)
endif()
add_test(NAME sdk_qt_demo_smoke COMMAND plc_qt_demo --smoke)
set_tests_properties(sdk_qt_demo_smoke PROPERTIES LABELS "sdk;ui")

# 6) Phase 1 SDK CTest
add_executable(sdk_phase1_test
    tests/sdk_phase1_test.cpp
)
set_target_properties(sdk_phase1_test PROPERTIES
    AUTOMOC OFF AUTORCC OFF AUTOUIC OFF
)
target_include_directories(sdk_phase1_test PRIVATE ${LADDER_SDK_INCLUDE_DIR})
target_link_libraries(sdk_phase1_test PRIVATE plc_runtime_c plc_client_c)
if(MSVC)
    target_compile_options(sdk_phase1_test PRIVATE /utf-8)
endif()
add_custom_command(TARGET sdk_phase1_test POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:plc_runtime_c>
        $<TARGET_FILE_DIR:sdk_phase1_test>
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:plc_client_c>
        $<TARGET_FILE_DIR:sdk_phase1_test>
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:ethercatlib>
        $<TARGET_FILE_DIR:sdk_phase1_test>
)
add_test(NAME sdk_phase1_test COMMAND sdk_phase1_test)
set_tests_properties(sdk_phase1_test PROPERTIES LABELS "sdk;unit;runtime")

# 7) Phase 3 UI C ABI CTest (zero Qt test executable driving ladderEditorHost.exe)
add_executable(sdk_phase3_test
    tests/sdk_phase3_test.cpp
)
set_target_properties(sdk_phase3_test PROPERTIES
    AUTOMOC OFF AUTORCC OFF AUTOUIC OFF
)
target_include_directories(sdk_phase3_test PRIVATE ${LADDER_SDK_INCLUDE_DIR})
target_link_libraries(sdk_phase3_test PRIVATE plc_runtime_c plc_ui_c user32)
if(MSVC)
    target_compile_options(sdk_phase3_test PRIVATE /utf-8)
endif()
add_test(NAME sdk_phase3_test COMMAND sdk_phase3_test)
set_tests_properties(sdk_phase3_test PROPERTIES LABELS "sdk;ui")
