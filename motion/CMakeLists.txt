# motion：纯 C++17 运动管理层（FR-9）。
# runtime（EtherCAT 运行时）与 editor（内嵌仿真调试）共同链接；test 可独立链接。
#
# 模块纯净度（TR-5.2）：不 find_package/链接 Qt、不链接 SOEM/ethercatlib、
# 不依赖 common —— 头与实现仅用 C++ 标准库。真机/fake 后端经 IMotionBackend
# 接缝注入（实现分别在 runtime 与 fake 测试工装里），因此本库可被 irvm 级
# 确定性测试独立链接。
add_library(motion STATIC
    src/UnitScale.cpp
    src/Clock.cpp
    src/Trajectory.cpp
    src/AxisSupervisor.cpp
)

# 显式关闭 Qt 自动化（根 CMake 全局置 ON）：motion 不允许出现任何 Qt 痕迹，
# 这行也是 TR-5.2 纯净度的机器可查证据之一。
set_target_properties(motion PROPERTIES AUTOMOC OFF AUTORCC OFF AUTOUIC OFF)

target_include_directories(motion PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
