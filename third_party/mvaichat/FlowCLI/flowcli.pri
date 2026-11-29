# 流程编译器核心(只依赖 QtCore)。flowc.exe 与 MVisionFlow 里的 AI 工具共用同一份实现,
# 避免两边各写一套 .flowsrc 语法与校验规则。
INCLUDEPATH += $$PWD

SOURCES += \
    $$PWD/catalog.cpp \
    $$PWD/compiler.cpp \
    $$PWD/flowsrcparser.cpp

HEADERS += \
    $$PWD/catalog.h \
    $$PWD/compiler.h \
    $$PWD/flowsrcparser.h
