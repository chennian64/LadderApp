# Ladder 梯形图编辑/执行库（LDmicro 2.3 移植，Qt6 动态库）
# 源文件清单与原 Ladder.pro 的 SOURCES 一致（loadsave.cpp 不参与编译）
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
    ldmicro.cpp
    linuxLD.cpp
    linuxUI.cpp
    lutdialog.cpp
    maincontrols.cpp
    miscutil.cpp
    resetdialog.cpp
    simpledialog.cpp
    simulate.cpp
    ldmicro.qrc      # AUTORCC 处理（icons/toolbox/*.svg 与 cn.qm 保持相对路径结构）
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
)
