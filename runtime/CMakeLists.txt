# runtimecore：运行时引擎核心（纯 C++17，无 Qt）。
# 独立运行时 ladderRuntime 与编辑器在线监控页（ladderEditor）共用。
add_library(runtimecore STATIC
    EtherCatBridge.cpp
    EtherCatMotionBackend.cpp   # motion 层 IMotionBackend 的 EtherCAT/真机实现
    FakeMotionBackend.cpp       # --fake：基周期确定性积分后端（Task 11）
    DeferredMotionBackend.cpp   # 总线阻塞动作锁外排空（TR-10.3）
    RuntimeEngine.cpp
    TraceBuffer.cpp    # Trace 采样环形缓冲（纯数据：抽点/触发沿/CSV；判据 trace_buffer_test）
    AlarmEngine.cpp    # 报警求值状态机（延时/回差/确认/事件环形缓冲；判据 runtime_alarm_test）
    AlarmHistoryStore.cpp  # 报警历史 JSONL 落盘（追加/容错加载/压缩重写）
    OnlineChange.cpp   # 在线修改（CODESYS Online Change）：锁外编译 + 周期边界换入
    BootProject.cpp    # 启动工程/保持区落盘介质（原子写，掉电不丢程序）
    Persistence.cpp    # 启动自动装载、RETAIN 持久化、诊断缓冲区、复位与单周期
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
    irnative  # IR 原生后端（IR -> C -> 本机机器码；不可用时自动回退解释器）
    motion    # 运动控制层（AxisSupervisor/规划器；后端接缝 IMotionBackend）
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
