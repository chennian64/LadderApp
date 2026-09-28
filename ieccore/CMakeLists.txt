# ieccore：IEC 61131-3 多语言核心库（纯 C++17，无 Qt）。
# IL/FBD/SFC 编译器 —— 统一编译为 common 的 IR，由 irvm 解释执行。
add_library(ieccore STATIC
    src/IlEngine.cpp
    src/FbdModel.cpp
    src/FbdCompiler.cpp
    src/SfcModel.cpp
    src/SfcCompiler.cpp
)

target_include_directories(ieccore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(ieccore PUBLIC common stengine)
