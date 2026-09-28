# EtherCatLib：SOEM 主站封装库（纯 C++，无 Qt）
# ECT_EXPORT 由 framework.h 定义为 __declspec(dllexport)（与原 vcxproj 一致）
add_library(ethercatlib SHARED
    dllmain.cpp
    EtherCatApi.cpp
    EtherCatManager.cpp
    pch.cpp
)

target_include_directories(ethercatlib
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/deps/include/soem
        ${CMAKE_CURRENT_SOURCE_DIR}/deps/include/osal
        ${CMAKE_CURRENT_SOURCE_DIR}/deps/include/osal/win32
        ${CMAKE_CURRENT_SOURCE_DIR}/deps/include/oshw/win32
        ${CMAKE_CURRENT_SOURCE_DIR}/deps/include/wpcap
)

target_link_libraries(ethercatlib PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/deps/lib/soem.lib
    ${CMAKE_CURRENT_SOURCE_DIR}/deps/lib/wpcap.lib
    ${CMAKE_CURRENT_SOURCE_DIR}/deps/lib/Packet.lib
    Ws2_32.lib
    Winmm.lib
    delayimp.lib
)

# 延迟加载 wpcap/Packet：缺 WinPcap 时进程仍可启动，调用时才报错
if(MSVC)
    target_link_options(ethercatlib PRIVATE
        /DELAYLOAD:wpcap.dll
        /DELAYLOAD:Packet.dll
    )
endif()
