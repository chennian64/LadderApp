# ladderEditor：Qt GUI 编辑器（嵌入 Ladder MainControl + ST 编辑 + EtherCAT 配置/在线监控）
add_executable(ladderEditor WIN32
    main.cpp
    EditorWindow.cpp
    EtherCatConfigDialog.cpp
    EsiImportDialog.cpp
    EtherCatMonitor.cpp
    DeviceClient.cpp      # LA1 协议上位机客户端（TCP + 帧编解码）
    ModbusClient.cpp      # Modbus TCP 主站（QTcpSocket + MBAP 事务配对）
    OpcUaClient.cpp       # OPC UA 客户端（open62541 同步 API 跑工作线程）
    DeviceManager.cpp     # 设备管理器页签（14 分组导航 + 读写页面）
    AppIcons.cpp
    StEditor.cpp
    StDebugger.cpp
    StHighlighter.cpp
    StPouEditor.cpp
    VarScope.cpp        # "未声明变量"符号分析（红色波浪线 + 添加变量弹窗的判定源）
    AddVarDialog.cpp    # 未声明变量的"添加变量"弹窗（落到当前 POU 变量表）
    PouDeclPane.cpp   # POU 声明区：CODESYS 十列声明表 / 源码 双形态
    IlEditor.cpp
    IlHighlighter.cpp
    FbdEditor.cpp
    SfcEditor.cpp
    ProjectExplorer.cpp
    ToolboxWidget.cpp
    MessagePanel.cpp
    VarTableWidget.cpp
    StandardLibrary.cpp   # 输入助手的内置标准库目录
    PouDialogs.cpp
    LibraryManagerDialog.cpp   # 库管理器（导入/删除/更新库 + 从工程导出建库）
    NetworkConfigDialog.cpp    # 网络组态（串口/网口协议与服务端口）
    TasksDialog.cpp
    MemoryDialog.cpp      # 记忆区对话框（MDialog 壳）
    MemoryPanel.cpp       # 记忆区主体（六区卡片 + 定位清单，对话框/资源使用表页签共用）
    SelfTest.cpp
    FramelessShell.cpp
    MDialog.cpp   # 主题一致的对话框基类/标题栏补装
    Theme.cpp     # 深/浅主题（ApplySavedTheme/SwitchTheme，main 启动时应用）
    editor.qrc   # dark.qss + 标题栏/应用 SVG 图标
)

target_link_libraries(ladderEditor PRIVATE
    ladder
    common
    stengine
    ieccore     # IL/FBD/SFC 模型与编译（多语言 POU 支持）
    irvm        # ST 调试内嵌仿真（IrInterpreter）
    runtimecore # 在线监控页内嵌运行时引擎（EtherCatBridge + RuntimeEngine）
    open62541   # OPC UA 栈（OpcUaClient 的同步客户端，third_party 合并版）
    QWKWidgets  # 无边框窗口（FramelessShell）
    Qt6::Svg    # AppIcons 内联 SVG 图标渲染（QSvgRenderer）
    Qt6::Network # LA1 设备通信（DeviceClient 的 QTcpSocket）
)

# ladder.dll / ethercatlib.dll 随 exe 输出（运行时同目录解析）
add_custom_command(TARGET ladderEditor POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:ladder> $<TARGET_FILE_DIR:ladderEditor>
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:ethercatlib> $<TARGET_FILE_DIR:ladderEditor>
)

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
