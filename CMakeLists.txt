cmake_minimum_required(VERSION 3.21)

project(LadderApp VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Qt 元对象/资源处理（ladder 库使用；editor stub 备用）
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Xml Svg Network Test PrintSupport)

if(MSVC)
    add_compile_options(/utf-8 /MP)
endif()

# common 先于 third_party/ladder：梯形图库要复用 common/TimeText 的日期时间字面量
# 解析（T#2s 这一份判据全仓只有一处，见 TimeText.hpp 的头注释），CMake 里被依赖的
# 目标必须先定义
add_subdirectory(common)
add_subdirectory(third_party/ladder)
add_subdirectory(third_party/ethercat)
add_subdirectory(third_party/qwindowkit)
add_subdirectory(third_party/mvaichat)
add_subdirectory(third_party/open62541)   # OPC UA 栈（runtime 服务器 + 编辑器客户端）
add_subdirectory(stengine)
add_subdirectory(ieccore)
add_subdirectory(irvm)
add_subdirectory(irnative)
add_subdirectory(motion)
add_subdirectory(editor)
add_subdirectory(runtime)
add_subdirectory(plctools)
add_subdirectory(ethercatsim)   # EtherCAT 虚拟从站模拟器（无 Qt，独立于运行时）
# CTest：断言要被纳入才能当回归门（审计 §12 验收口径第 2 条）。
# 具体分组与标签在 test/CMakeLists.txt 末尾。
enable_testing()
add_subdirectory(sdk)           # C ABI SDK（plc_runtime_c / plc_client_c / ui）
add_subdirectory(test)
