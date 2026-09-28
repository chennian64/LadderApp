cmake_minimum_required(VERSION 3.21)

project(LadderApp VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Qt 元对象/资源处理（ladder 库使用；editor stub 备用）
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Xml Svg Network)

if(MSVC)
    add_compile_options(/utf-8 /MP)
endif()

add_subdirectory(third_party/ladder)
add_subdirectory(third_party/ethercat)
add_subdirectory(third_party/qwindowkit)
add_subdirectory(third_party/open62541)   # OPC UA 栈（runtime 服务器 + 编辑器客户端）
add_subdirectory(common)
add_subdirectory(stengine)
add_subdirectory(ieccore)
add_subdirectory(irvm)
add_subdirectory(editor)
add_subdirectory(runtime)
add_subdirectory(test)
