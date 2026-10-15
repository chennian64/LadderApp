# Ladder 梯形图编辑/执行库（LDmicro 2.3 移植，Qt6 动态库）
# 源文件清单与原 Ladder.pro 的 SOURCES 一致。原 loadsave.cpp（.ld 文本格式
# 读写）已删除：它不在本清单里、全树无人引用，且仍用 Prog/Error()/_() 等早已
# 改名或移除的旧 API，真编不过。活的读写路径在 circuit.cpp（load/save）。
# 同理 draw.cpp.bak_insn / draw.cpp.bak_stcall 两个 2026-09 的残留副本也已删除
# —— 它们不参与编译，但 glob 式审查会读到，已造成过幻觉结论。
add_library(ladder SHARED
    Config.cpp
    circuit.cpp
    coildialog.cpp
    commentdialog.cpp
    contactsdialog.cpp
    draw.cpp
    export.cpp
    insertassistant.cpp   # CODESYS 式"输入助手"目录选择器
    intcode.cpp
    iolist.cpp
    lang.cpp
    ldmetrics.cpp         # 度量族单出处（P1：LdMetrics + 字体实测诊断）
    ldcell.cpp            # cell/布局层（P2/P3：诊断计数 + 档位环境解析）
    ldneighbor.cpp        # 元素级四邻查询/双向链（CODESYS GfxCellBoundsList 移植，无 Qt）
    ldmicro.cpp
    linuxLD.cpp
    linuxUI.cpp
    lutdialog.cpp
    maincontrols.cpp
    miscutil.cpp
    resetdialog.cpp
    simpledialog.cpp
    simulate.cpp
    ldmicro.qrc      # AUTORCC 处理（icons/toolbox/*.svg 保持相对路径结构；cn.qm 已退役不再打包）
)

target_compile_definitions(ladder PRIVATE LD_LIBRARY)

# drawwindow.h 含 Q_OBJECT 但无同名 drawwindow.cpp（实现位于 draw.cpp），
# AUTOMOC 不会为它生成编译单元，此处显式 moc（与 qmake 对 HEADERS 的行为一致）
qt6_wrap_cpp(LADDER_EXTRA_MOC drawwindow.h)
target_sources(ladder PRIVATE ${LADDER_EXTRA_MOC})

target_include_directories(ladder PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(ladder PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Xml
    Qt6::Svg
    # 定时器整定值的标准时间格式（T#2s / T#200ms）复用 common/TimeText：同一套字面量
    # 形态在词法层、运行期、梯形图三处都要认，各写一份早晚会互相漂移
    common
)
