# runtimecore：运行时引擎核心（纯 C++17，无 Qt）。
# 独立运行时 ladderRuntime 与编辑器在线监控页（ladderEditor）共用。
add_library(runtimecore STATIC
    EtherCatBridge.cpp
    RuntimeEngine.cpp
    DeviceServer.cpp   # 设备服务：上位机（设备管理器）经 LA1 协议接入
    ModbusMap.cpp      # Modbus 地址映射表（服务端与 LA1 GetMap 共用）
    ModbusServer.cpp   # Modbus TCP 服务端（runtime = 从站）
    OpcUaServer.cpp    # OPC UA 服务端（open62541，runtime = 服务器）
    NetSock.cpp        # 网络传输件：Winsock TCP/UDP + Win32 串口
    SerialPort.cpp     # 串口传输（Modbus RTU / 自由协议）
    NetworkDriver.cpp  # 网络驱动框架 + 驱动管理器底座
    NetModbus.cpp      # Modbus 驱动：RTU 主/从 + TCP 主/从
    NetMelsec.cpp      # 三菱 MC 3E 主站
    NetEip.cpp         # EtherNet/IP CIP scanner/adapter
    NetRaw.cpp         # 自由协议（字节流 ↔ 映像）
)

target_include_directories(runtimecore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(runtimecore PUBLIC
    common
    stengine
    ieccore   # IL/FBD/SFC 编译器（多语言 POU 分派编译）
    irvm      # IR 解释器（runtime/irvm 抽出的共用静态库）
    ethercatlib
    open62541 # OPC UA 栈（third_party 合并版单文件）
    Winmm     # timeBeginPeriod/timeEndPeriod
    ws2_32    # 设备服务 TCP 监听（Winsock2）
    iphlpapi  # 网卡/路由枚举（GetAdaptersAddresses/GetIpForwardTable2）
)

# ladderRuntime：纯 C++17 Console 运行时（禁止任何 Qt 依赖）
add_executable(ladderRuntime
    main.cpp
)
target_link_libraries(ladderRuntime PRIVATE runtimecore)

# POST_BUILD 拷贝 ethercatlib.dll 到运行时输出目录
add_custom_command(TARGET ladderRuntime POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:ethercatlib>
        $<TARGET_FILE_DIR:ladderRuntime>
)
