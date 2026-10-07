# ethercatsim：协议级 EtherCAT 虚拟从站（虚拟伺服 + 虚拟 IO 端子）。
#
# 纯 C++17、无 Qt。只有 PcapTransport 依赖 Npcap（复用 third_party/ethercat/deps
# 里那份 wpcap.lib/Packet.lib 与头文件，不另引第三方）。
add_library(ethercatsimcore STATIC
    src/EcFrame.cpp        # 帧/数据报字节布局与解析
    src/SiiBuilder.cpp     # SII（EEPROM）映像构造
    src/CoeServer.cpp      # CoE 邮箱 SDO 服务（快速/分段）
    src/VirtualSlave.cpp   # 虚拟 ESC：寄存器/RAM/SM/FMMU/AL/邮箱
    src/VirtualDrive.cpp   # 虚拟伺服（CiA402）
    src/VirtualIo.cpp      # 虚拟数字量 IO 端子
    src/SimRing.cpp        # 环调度与寻址规则
    src/Topology.cpp       # 拓扑文本 → 从站装配
    src/PcapTransport.cpp  # 真实网卡收发（收一帧 → 处理 → 同源回发）
)

target_include_directories(ethercatsimcore
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/ethercat/deps/include/wpcap
)

target_link_libraries(ethercatsimcore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/ethercat/deps/lib/wpcap.lib
    ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/ethercat/deps/lib/Packet.lib
    Ws2_32.lib
    Iphlpapi.lib
)

# 延迟加载 wpcap/Packet：只有 PcapTransport 真要抓包时才需要 Npcap。
# 不这么做的话，单测（只测帧/邮箱/过程数据，不用网卡）在没装 Npcap 的机器上
# 会因为缺 DLL 起不来——那是环境缺件，不是测试失败。
if(MSVC)
    target_link_options(ethercatsimcore PUBLIC /DELAYLOAD:wpcap.dll /DELAYLOAD:Packet.dll)
    target_link_libraries(ethercatsimcore PUBLIC delayimp.lib)
endif()

# ethercatSim：命令行模拟器（--list/--adapter/--topology，带交互面板）
add_executable(ethercatSim src/main.cpp)
target_link_libraries(ethercatSim PRIVATE ethercatsimcore)
# 运行需要 ethercatlib 吗？不需要：模拟器自己就是从站侧，只依赖 Npcap。
# 但 wpcap.dll 要拷到输出目录不是我们的事（Npcap 装在系统里）
