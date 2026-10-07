# irnative：IR -> 本机机器码后端（C 代码生成 + 本机编译器驱动 + 动态库加载）。
#
# 依赖取向与 irvm 一致：纯 C++17 + STL，不引入 Qt/EtherCAT。运行期（ladderRuntime）
# 与编辑器仿真都可以链它；不链也能跑 —— 它的全部能力都是"锦上添花"，
# 拿不到编译器时解释器照常工作。
add_library(irnative STATIC
    src/CToolchain.cpp
    src/DynLib.cpp
    src/IrCWriter.cpp
    src/IrNativeRuntime.cpp
)

target_include_directories(irnative PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

# 生成的 C 源码要 include LadderAbi.h，而它是被**外部编译器**（不是本工程的
# 构建系统）读取的，所以头文件路径必须以字符串形式传进运行期。
target_compile_definitions(irnative PRIVATE
    LADDER_IRNATIVE_INCLUDE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(irnative PUBLIC common irvm)

if(WIN32)
    # CreateProcess / LoadLibrary
    target_link_libraries(irnative PRIVATE kernel32)
endif()
