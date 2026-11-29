include(../Build.pri)
QT += core gui widgets webenginewidgets network concurrent
# 本工程嵌的是 Web 前端产物（assistant-ui.js / aui-*.js / three.min.js 等 ESM 模块，
# 含 import/export），不是 QML 资源。Qt Creator 的 kit 若勾选 "Qt Quick Compiler"，
# 会给 qmake 命令行追加 CONFIG+=qtquickcompiler，qmake 便对 markdown.qrc 里每个 .js
# 生成 *_js.cpp 规则并调用 qmlcachegen —— QML 的 JS 引擎不支持 import，编译期直接报
# "Unexpected token `import'"。
# qmake 命令行默认 -before（先于 .pro 求值），所以这里减掉能覆盖 kit 的设置。
CONFIG -= qtquickcompiler qtquickcompiler-forced
DEFINES += QT_DEPRECATED_WARNINGS
#DEFINES += OPENER_WITH_TRACES
# Perf probe (GUI-thread heartbeat + perf_probe.log flush): enabled 2026-09-27 for the
# "still stutters when the stream lands in the committed message" investigation.
# The probe's data members live OUTSIDE the #ifdef in AIChatRender.h, so toggling this
# does not change sizeof(AIChatRender) -- no ABI break, no consumer rebuild needed.
# (MVAIChat.pro has the same switch, but its sampler members ARE inside the #ifdef --
#  enabling that one would change sizeof(AIChatDialog), so leave it off.)
# 2026-09-28 调试结束，探针关闭（重开 = 去掉下一行注释并重编 MarkdownRender）
# 2026-10-30 重新打开：与 MVAIChat 的 GUI-stall 采样器配套（guiStall drift/cpu 心跳 +
#   前端 perfLog 通道落盘 perf_probe.log）。本文件不改 ABI，只需重编 MarkdownRender。
# 2026-10-30 晚 收工关闭（与 MVAIChat/MVisionAIAgent 同批）。本文件关掉后
#   AIChatRender::perfLog 退化为 no-op：前端 perfProbe 通道随之失效（它 10-23 已关）。
# 2026-11-02 重新打开（与 MVAIChat/MVisionAIAgent 同批）。本文件不改 ABI。
# 2026-11-02 收工关闭（与 MVAIChat/MVisionAIAgent 同批）。
# 2026-11-05 重新打开：对话卡顿复现，前端 perfProbe 需要 perfLog 通道落盘。
# 2026-11-05 收工关闭（与 MVAIChat/MVisionAIAgent 同批）。
# 2026-11-11 重新打开：多子代理并发卡顿复现（与 MVAIChat/MVisionAIAgent/MVisionFlow/
#   MVToolBase 同批，size of AIChatDialog 相关的宿主必须同进同退）。
# 2026-11-11 收工关闭（与 MVAIChat 同批）。根因在进程外（IFEO 的 gflags UST），
#   前端 perfLog 通道也随本开关一起停用。重开时五处必须同时取消注释。
#DEFINES += MV_PERF_PROBE

# 探针栈要解析到本模块的函数与行号，必须带 PDB —— 与 MVAIChat.pro 同一开关。
# 缺了这段时 MarkdownRender 的帧在 stall_stack.log 里只能显示 `+0x偏移`
# （符号来自导出表，PDB 没有），AIChatRender 内部到底停在哪一行完全看不到。
win32:msvc {
    contains(DEFINES, MV_PERF_PROBE) {
        QMAKE_CXXFLAGS_RELEASE += /Zi /FS
        QMAKE_LFLAGS_RELEASE += /DEBUG
    }
}
contains(DEFINES,CUSTOM_USER){
}else{
    QMAKE_TARGET_PRODUCT = "MVisionFlow"
    QMAKE_TARGET_COMPANY = "Suzhou YunJue"
    QMAKE_TARGET_DESCRIPTION = "MVisionFlow MachineVision markdown library"
}
QMAKE_TARGET_COPYRIGHT = "Copyright(C) 2026"
CONFIG += unversioned_libname
CONFIG += skip_target_version_ext
HEADERS = \
    CustomWebPage.h \
    CustomWebView.h \
    mddefines.h \
    MarkdownRender.h \
    MarkdownView.h \
    BackupManager.h \
    IRemoteFileSystem.h \
    AIChatRender.h \
    FileToolEngine.h \
    ScreenCoordMath.h \
    ProjectPathMath.h \
    BackgroundCommandManager.h \
    LocalFileSchemeHandler.h \
    ShellResolver.h \
    ProcessJob.h \
    RgBridge.h \
    TextEncoding.h
SOURCES = \
    CustomWebView.cpp \
    CustomWebPage.cpp \
    MarkdownRender.cpp \
    MarkdownView.cpp \
    BackupManager.cpp \
    AIChatRender.cpp \
    FileToolEngine.cpp \
    BackgroundCommandManager.cpp \
    LocalFileSchemeHandler.cpp \
    TextEncoding.cpp
TEMPLATE = lib
DEFINES += MDLIB_LIBRARY
DEFINES += MDFLIB_DLL

RESOURCES += \
    markdown.qrc

# ── 输入模拟工具平台库链接 ──
# Windows: user32 (SendInput, mouse_event, keybd_event)
# Linux: X11 + XTest (libXtst)
# macOS: ApplicationServices + Carbon (CGEvent)
win32 {
    LIBS += -luser32
}

# ── 内嵌 ripgrep 引擎（Rust staticlib）──
# 把 grep-searcher/grep-regex/ignore 编成静态库直接链进本 DLL，替掉“起 rg.exe 子进程
# 再解析 --json”的老路径：省掉每次 ~65ms 的进程创建，且能协作取消。
#
# 产物不入库（20MB+）。构建前先跑 rg_bridge/build.bat 生成；.lib 不存在时下面整块
# 不生效，FileToolEngine 自动回退到 rg.exe 路径 —— 行为与旧版完全一致，不会因为
# 某台机器没装 Rust 就编不过。
RG_BRIDGE_LIB = $$PWD/rg_bridge/target/x86_64-pc-windows-msvc/release/rg_bridge.lib
win32-msvc:exists($$RG_BRIDGE_LIB) {
    DEFINES += MV_EMBEDDED_RG
    LIBS += "$$RG_BRIDGE_LIB"
    # Rust std 在 MSVC 下要这几个系统库；漏了会报 LNK2019 一大堆未解析符号。
    LIBS += ws2_32.lib userenv.lib bcrypt.lib ntdll.lib advapi32.lib ole32.lib
    message("rg_bridge: embedded ripgrep engine ENABLED")
} else {
    message("rg_bridge: lib not found, grep will fall back to rg.exe")
}
unix:!macx {
    LIBS += -lX11 -lXtst
}
macx {
    LIBS += -framework ApplicationServices -framework Carbon
}
