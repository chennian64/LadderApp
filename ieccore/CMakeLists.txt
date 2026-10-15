# ieccore：IEC 61131-3 多语言核心库（纯 C++17，无 Qt）。
# IL/FBD/SFC 编译器 —— 统一编译为 common 的 IR，由 irvm 解释执行。
add_library(ieccore STATIC
    src/IlEngine.cpp
    src/FbdModel.cpp
    src/FbdCompiler.cpp
    src/SfcModel.cpp
    src/SfcCompiler.cpp
    src/CfcModel.cpp     # CFC（连续功能图）模型：结构口径对齐 CODESYS CFCObject
    src/CfcCompiler.cpp  # CFC -> ST 文本 -> stengine，与 SFC 动作体同一条包装路
    src/SfcFlags.cpp     # SFC 运行期标志（CODESYS FlagDefinition 15 项 + 槽名契约）
    src/PlcOpenXml.cpp   # IEC 61131-10（PLCopen TC6）工程交换：ST/IL/FBD + 全局 + 任务
    src/PlcOpenSfc.cpp   # IEC 61131-10：SFC 体导入导出（TC6 v2.01 schema）
    src/PlcOpenLd.cpp    # IEC 61131-10：LD 体导入导出（TC6 v2.01 schema）
)

target_include_directories(ieccore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(ieccore PUBLIC common stengine)
