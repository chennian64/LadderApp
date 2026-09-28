# irvm：IR 解释器静态库（纯 C++17，无 Qt/EtherCAT 依赖）。
# runtime（EtherCAT 运行时）与 editor（内嵌仿真调试）共用。
add_library(irvm STATIC
    src/IrInterpreter.cpp
)

target_include_directories(irvm PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(irvm PUBLIC common)
