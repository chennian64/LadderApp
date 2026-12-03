# editorcore：编辑器核心静态库（可供 ladderEditor、ladderEditorHost 及同版本 Qt6 SDK 复用）
option(LADDER_ENABLE_AI "Enable embedded MVAIChat AI assistant in editor" ON)

set(EDITORCORE_SOURCES
    EditorCoreInit.cpp
    RuntimeExe.cpp         # 虚拟 PLC 子进程启动器（裸 CreateProcess，替代 QProcess.start）
    EditorWindow.cpp
    EditorSettings.cpp   # 编辑器环境设置中枢（字体/缩进/深浅语法配色 + 实时广播）
    EtherCatConfigDialog.cpp
    EsiImportDialog.cpp
    EtherCatMonitor.cpp
    EdgeMonitorPanel.cpp   # 微分监视器：登记 BOOL 变量按快照帧计上升/下降沿
    SfcFlagPanel.cpp       # SFC 运行期标志面板：12 个已实现标志的实时值 + 输入标志置/清按钮
    LocalHsioPanel.cpp     # 本地高速IO 配置页（端子轨/高速计数器/PWM/滤波/停止输出）
    BasicInstrPanel.cpp     # 基础指令测试面板（LA1 上位机仿真，清单来自 test/basic_instr_sample）
    DeviceClient.cpp      # LA1 协议上位机客户端（TCP + 帧编解码）
    ModbusClient.cpp      # Modbus TCP 主站（QTcpSocket + MBAP 事务配对）
    OpcUaClient.cpp       # OPC UA 客户端（open62541 同步 API 跑工作线程）
    DeviceManager.cpp     # 设备管理器页签（15 分组导航 + 读写页面）
    DeviceRepositoryDialog.cpp  # 设备存储库（安装/卸载 .lddev 设备描述）
    DeviceScanner.cpp     # 网段扫描（对每个地址发 LA1 Hello，协议零变更）
    DeviceScanDialog.cpp  # 扫描结果对话框（用作连接地址 / 加为设备）
    TraceChart.cpp        # Trace 曲线视图（只画已取回的数据，不发起请求）
    TraceCursor.cpp       # 双游标测量（dt / 每路差值；纯 C++，无 Qt）
    AppIcons.cpp
    StEditor.cpp
    StDebugger.cpp
    StHighlighter.cpp
    StPouEditor.cpp
    VarScope.cpp        # "未声明变量"符号分析（红色波浪线 + 添加变量弹窗的判定源）
    AddVarDialog.cpp    # 未声明变量的"添加变量"弹窗（落到当前 POU 变量表）
    PouDeclPane.cpp   # POU 声明区：声明表 / 源码 双形态；运行期同一张表即监控表
    IlEditor.cpp
    IlHighlighter.cpp
    FbdEditor.cpp
    CfcEditor.cpp
    SfcEditor.cpp
    ProjectExplorer.cpp
    ToolboxWidget.cpp
    MessagePanel.cpp
    DiagI18n.cpp           # 诊断显示端短语英文化（方案 B；词表见 build/gen_diag_i18n.py）
    FindReplaceDialog.cpp   # 编辑→查找/替换（非模态，作用于当前页的文本编辑器）
    OptionsDialog.cpp       # 工具→选项…（主题/进制/布局/查找默认 收口 + 快捷键现状表）
    OperandSizesDialog.cpp  # "操作数尺寸"弹窗（CODESYS OperandSizesDialog：操作数格宽/高）
    PrintPaginate.cpp       # print/export pagination maths (Shrink continuation / Poster tiling / avoidCut / cut marks)
    PrepareValueDialog.cpp  # CODESYS 式"准备值"对话框（在线监视态双击值弹出）
    VarTableWidget.cpp
    StandardLibrary.cpp   # 输入助手的内置标准库目录
    PouDialogs.cpp
    LibraryManagerDialog.cpp   # 库管理器（导入/删除/更新库 + 从工程导出建库）
    NetworkConfigDialog.cpp    # 端口与协议组态（串口/网口协议与服务端口）
    DeviceCatalog.cpp        # 设备目录（内置型号表 + 用户 ESI 设备库，供网络组态拖入）
    EcatTopologyView.cpp     # EtherCAT 网络拓扑画布（主站 + 从站链路，拖入/重排/删除）
    NetTopologyDialog.cpp    # 网络组态页签（拓扑 + 设备目录 + 从站参数）
    TasksDialog.cpp
    MotionConfigDialog.cpp   # 运动组态（轴组 / 凸轮表 + 曲线预览）
    RetainVarsDialog.cpp     # 掉电保持变量（RETAIN / PERSISTENT 总览与编辑）
    SymbolConfigDialog.cpp   # 符号配置（对外导出符号清单）
    AlarmConfigDialog.cpp    # 报警配置（工程侧定义；状态在设备管理器「报警」页）
    AlarmTextListDialog.cpp  # 报警组文本列表（按报警名索引 + 多语言列）
    RecipeDialog.cpp         # 配方（读当前值 / 写入设备，走 LA1 GetVars/SetVars）
    VisualizationDialog.cpp  # 可视化（画面元素 + 在线预览）
    MemoryDialog.cpp      # 记忆区对话框（MDialog 壳）
    MemoryPanel.cpp       # 记忆区主体（六区卡片 + 定位清单，对话框/资源使用表页签共用）
    CrossRef.cpp          # 交叉引用表面板（过滤 + 引用清单 + 跳转请求）
    CrossRefIndex.cpp     # 交叉引用索引（纯数据层，crossref_test 也在控制台里跑它）
    StaticAnalysis.cpp    # 静态分析与代码度量（SA001-SA006 + 度量报告对话框）
    PlcTestManager.cpp    # 产品内 PLC 单元测试管理器（对齐 §4.4）
    HelpManualDialog.cpp  # 内置离线帮助手册与 IEC 61131-3 参考（对齐 §4.5）
    GitControlDialog.cpp  # Git 版本控制集成面板（对齐 §4.1）
    DebugFlowPanel.cpp    # 独立调试流程控制面板（对齐 §3.6 ④）
    DiffCore.cpp          # generic 4-state diff core (LCS alignment + Same/Added/Deleted/Changed + navigation)
    DiffJson.cpp          # shared JSON normalisation for the diff adapters (drop x/y, comments, whitespace)
    LdDiff.cpp            # LD rung-level diff adapter (project JSON -> normalized per-rung keys + labels)
    SfcDiff.cpp           # SFC element-level diff adapter (chart JSON -> step/transition/action keys)
    CfcDiff.cpp           # CFC element-level diff adapter (graph -> element/connection keys + merge)
    ProjectDiff.cpp       # project-level compare (POU alignment by name + per-POU content diff)
    DiffView.cpp          # embedded diff viewer (side-by-side table + next/prev + accept/reject)
    SelfTest.cpp
    FramelessShell.cpp
    MDialog.cpp   # 主题一致的对话框基类/标题栏补装
    Theme.cpp     # 深/浅主题（ApplySavedTheme/SwitchTheme，main 启动时应用）
    AppLanguage.cpp       # 界面语言中枢（ui/language 偏好 + 启动装 :/i18n/*.qm）
    editor.qrc   # dark.qss + 标题栏/应用 SVG 图标
)

if(LADDER_ENABLE_AI)
    list(APPEND EDITORCORE_SOURCES
        ai/EditorPlcToolEngine.cpp  # 进程内 PLC AI 工具桥接（复用 plctools::PlcToolEngine）
    )
endif()

add_library(editorcore STATIC ${EDITORCORE_SOURCES})

target_include_directories(editorcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(editorcore PUBLIC
    ladder
    common
    stengine
    ieccore     # IL/FBD/SFC 模型与编译（多语言 POU 支持）
    irvm        # ST 调试内嵌仿真（IrInterpreter）
    runtimecore # 在线监控页内嵌运行时引擎（EtherCatBridge + RuntimeEngine）
    plctools    # PLC AI 工具核心引擎（与 ladderCli / ladderMcp 共用）
    open62541   # OPC UA 栈（OpcUaClient 的同步客户端，third_party 合并版）
    QWKWidgets  # 无边框窗口（FramelessShell）
    Qt6::Svg    # AppIcons 内联 SVG 图标渲染（QSvgRenderer）
    Qt6::Network # LA1 设备通信（DeviceClient 的 QTcpSocket）
    Qt6::PrintSupport # 文件→打印当前图形页（QPrinter/QPrintDialog）
)

if(LADDER_ENABLE_AI)
    target_link_libraries(editorcore PUBLIC MVAIChat)
    target_compile_definitions(editorcore PUBLIC LADDER_ENABLE_AI=1)
endif()

if(MSVC)
    target_compile_options(editorcore PRIVATE /bigobj)
endif()

# ladderEditor：Qt GUI 编辑器（嵌入 Ladder MainControl + ST 编辑 + EtherCAT 配置/在线监控）
add_executable(ladderEditor WIN32
    main.cpp
)

# 资源管理器里 exe 的文件图标只认 PE 里的 RT_GROUP_ICON：把 res/app.ico 编进 exe。
# 路径写成绝对路径交给 rc.exe（它按构建目录解析相对路径）。
if(WIN32)
    enable_language(RC)
    set(LADDER_APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/res/app.ico")
    # 换图标只需改 res/app.ico 再编译：让配置阶段也盯着它，.rc 才会被重写、重编
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${LADDER_APP_ICON}")
    configure_file(ladderEditor.rc.in "${CMAKE_CURRENT_BINARY_DIR}/ladderEditor.rc" @ONLY)
    target_sources(ladderEditor PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/ladderEditor.rc")
endif()

target_link_libraries(ladderEditor PRIVATE
    editorcore
    Qt6::Test   # --uitest 的真实鼠标/键盘事件（QTest::mouseClick / keyClicks）
)

# --shot/--uitest 夹具的 main 帧很大（/RTC1 下所有子作用域的局部量合计在
# 1MB 默认栈保留的边缘，加几十字节就会在调用最深的探针里 0xC00000FD：
# 事件日志 P7=c00000fd、EXIT=127）。保留提到 32MB，一劳永逸。
target_link_options(ladderEditor PRIVATE "/STACK:33554432")
if(MSVC)
    # EditorWindow.cpp / main.cpp 模板与调试节数在 Debug 下易触及 65535 COFF 上限（C1128）
    target_compile_options(ladderEditor PRIVATE /bigobj)
endif()

# ladder.dll / ethercatlib.dll / MVAIChat 运行时 DLL 随 exe 输出（运行时同目录解析）
add_custom_command(TARGET ladderEditor POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:ladder> $<TARGET_FILE_DIR:ladderEditor>
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:ethercatlib> $<TARGET_FILE_DIR:ladderEditor>
)
if(LADDER_ENABLE_AI)
    add_custom_command(TARGET ladderEditor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:MVAIChat> $<TARGET_FILE_DIR:ladderEditor>
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:MVUtilAI> $<TARGET_FILE_DIR:ladderEditor>
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:MarkdownRender> $<TARGET_FILE_DIR:ladderEditor>
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:QZXing> $<TARGET_FILE_DIR:ladderEditor>
    )
endif()

# Qt 运行时部署：复制 Qt6*.dll、platforms/qwindows.dll 等到 exe 目录，
# 使 ladderEditor 脱离 PATH/Qt 安装目录双击直接运行（否则报"no Qt platform plugin"）。
find_program(WINDEPLOYQT_EXE windeployqt
    HINTS "${Qt6_DIR}/../../../bin"
    REQUIRED
)
add_custom_command(TARGET ladderEditor POST_BUILD
    COMMAND "${WINDEPLOYQT_EXE}"
        --no-translations --no-system-d3d-compiler --no-opengl-sw --no-quick-import
        "$<TARGET_FILE:ladderEditor>"
    VERBATIM
)
