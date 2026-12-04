# QWindowKit（vendored 自 stdware/qwindowkit 1.5.1.0，Apache-2.0，见 LICENSE）。
# 精简静态库构建：仅 Windows + Widgets 模块（替代上游依赖 qmsetup 的 CMake 体系）。
# include 结构在 build 目录生成：公共头 <QWKCore/xxx.h>、私有头 <QWKCore/private/xxx_p.h>，
# 供源码内部与消费侧（editor）统一按前缀包含。
if(Qt6_VERSION VERSION_GREATER_EQUAL "6.10.0")
    find_package(Qt6 REQUIRED COMPONENTS CorePrivate GuiPrivate)
endif()
set(QWK_INCLUDE_DIR ${CMAKE_CURRENT_BINARY_DIR}/include)

set(_qwk_core_pub qwkglobal.h windowagentbase.h styleagent.h qwindowkit_windows.h)
set(_qwk_core_priv qwkglobal_p.h windowagentbase_p.h windowitemdelegate_p.h
    systemwindow_p.h qwkwindowsextra_p.h windows10borderhandler_p.h
    abstractwindowcontext_p.h qtwindowcontext_p.h win32windowcontext_p.h
    nativeeventfilter_p.h sharedeventfilter_p.h winidchangeeventfilter_p.h
    styleagent_p.h)
set(_qwk_widgets_pub qwkwidgetsglobal.h widgetwindowagent.h)
set(_qwk_widgets_priv widgetwindowagent_p.h widgetitemdelegate_p.h)

# 按文件名在 core 树中定位（根目录或 contexts/kernel/shared/style 子目录）
function(_qwk_copy_header _name _subdir)
    set(_srcp ${CMAKE_CURRENT_SOURCE_DIR}/src/core/${_name})
    if(NOT EXISTS ${_srcp})
        file(GLOB _srcp ${CMAKE_CURRENT_SOURCE_DIR}/src/core/*/${_name})
    endif()
    file(COPY ${_srcp} DESTINATION ${QWK_INCLUDE_DIR}/QWKCore${_subdir})
endfunction()

foreach(_h IN ITEMS ${_qwk_core_pub})
    _qwk_copy_header(${_h} "")
endforeach()
foreach(_h IN ITEMS ${_qwk_core_priv})
    _qwk_copy_header(${_h} "/private")
    _qwk_copy_header(${_h} "")
endforeach()
foreach(_h IN ITEMS ${_qwk_widgets_pub})
    file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/src/widgets/${_h} DESTINATION ${QWK_INCLUDE_DIR}/QWKWidgets)
endforeach()
foreach(_h IN ITEMS ${_qwk_widgets_priv})
    file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/src/widgets/${_h} DESTINATION ${QWK_INCLUDE_DIR}/QWKWidgets/private)
    file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/src/widgets/${_h} DESTINATION ${QWK_INCLUDE_DIR}/QWKWidgets)
endforeach()
# contexts/style 等子目录私有头（private/ 前缀引用 + 跨子目录相对引用双保险）
foreach(_d contexts kernel shared style)
    file(GLOB _sub_priv ${CMAKE_CURRENT_SOURCE_DIR}/src/core/${_d}/*_p.h)
    foreach(_f IN LISTS _sub_priv)
        get_filename_component(_n ${_f} NAME)
        if(NOT EXISTS ${QWK_INCLUDE_DIR}/QWKCore/private/${_n})
            file(COPY ${_f} DESTINATION ${QWK_INCLUDE_DIR}/QWKCore/private)
        endif()
    endforeach()
endforeach()
configure_file(etc/include/QWKCore/qwkconfig.h ${QWK_INCLUDE_DIR}/QWKCore/qwkconfig.h COPYONLY)

# ---- QWKCore：平台窗口上下文（Win32 后端 + Qt 兜底）+ StyleAgent ----
add_library(QWKCore STATIC
    src/core/qwkglobal.h
    src/core/qwkglobal_p.h
    src/core/qwkglobal.cpp
    src/core/windowagentbase.h
    src/core/windowagentbase_p.h
    src/core/windowagentbase.cpp
    src/core/windowitemdelegate_p.h
    src/core/windowitemdelegate.cpp
    src/core/kernel/nativeeventfilter_p.h
    src/core/kernel/nativeeventfilter.cpp
    src/core/kernel/sharedeventfilter_p.h
    src/core/kernel/sharedeventfilter.cpp
    src/core/kernel/winidchangeeventfilter_p.h
    src/core/kernel/winidchangeeventfilter.cpp
    src/core/shared/systemwindow_p.h
    src/core/shared/qwkwindowsextra_p.h
    src/core/shared/windows10borderhandler_p.h
    src/core/contexts/abstractwindowcontext_p.h
    src/core/contexts/abstractwindowcontext.cpp
    src/core/contexts/qtwindowcontext_p.h
    src/core/contexts/qtwindowcontext.cpp
    src/core/contexts/win32windowcontext_p.h
    src/core/contexts/win32windowcontext.cpp
    src/core/qwindowkit_windows.h
    src/core/qwindowkit_windows.cpp
    src/core/style/styleagent.h
    src/core/style/styleagent_p.h
    src/core/style/styleagent.cpp
    src/core/style/styleagent_win.cpp
)
add_library(QWindowKit::Core ALIAS QWKCore)

target_compile_definitions(QWKCore PUBLIC QWK_CORE_STATIC)
target_compile_features(QWKCore PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(QWKCore PRIVATE /utf-8)
endif()

target_include_directories(QWKCore
    PUBLIC ${QWK_INCLUDE_DIR}
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/core
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core/contexts
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core/kernel
        ${CMAKE_CURRENT_SOURCE_DIR}/src/core/shared
)

target_link_libraries(QWKCore PRIVATE
    Qt6::Core Qt6::CorePrivate Qt6::Gui Qt6::GuiPrivate
    user32 gdi32 shell32 uxtheme dwmapi
)

# ---- QWKWidgets：QtWidgets 无边框窗口代理（WidgetWindowAgent）----
add_library(QWKWidgets STATIC
    src/widgets/qwkwidgetsglobal.h
    src/widgets/widgetwindowagent.h
    src/widgets/widgetwindowagent_p.h
    src/widgets/widgetwindowagent.cpp
    src/widgets/widgetwindowagent_win.cpp
    src/widgets/widgetitemdelegate_p.h
    src/widgets/widgetitemdelegate.cpp
)
add_library(QWindowKit::Widgets ALIAS QWKWidgets)

target_compile_definitions(QWKWidgets PUBLIC QWK_WIDGETS_STATIC)
target_compile_features(QWKWidgets PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(QWKWidgets PRIVATE /utf-8)
endif()

target_include_directories(QWKWidgets
    PUBLIC ${QWK_INCLUDE_DIR}
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/widgets
)

target_link_libraries(QWKWidgets PUBLIC QWKCore PRIVATE Qt6::Widgets Qt6::CorePrivate Qt6::GuiPrivate)
