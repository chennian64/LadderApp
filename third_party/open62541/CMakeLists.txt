# open62541 —— OPC UA（IEC 62541）C 语言栈，官方 v1.5.8 合并版单文件，MPL-2.0。
# 来源：https://github.com/open62541/open62541/releases/tag/v1.5.8
# 本地裁剪（见 open62541.h 顶部注释）：
#   1) 架构宏由生成机的 POSIX 改为 UA_ARCHITECTURE_WIN32（否则拉 pthread.h）；
#   2) 关闭 UA_ENABLE_ENCRYPTION_MBEDTLS —— 合并版不含 mbedtls 源码，
#      本项目 OPC UA 只用 SecurityPolicy None，不需要加密。
add_library(open62541 STATIC open62541.c)

target_include_directories(open62541 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

if(MSVC)
    # 第三方合并文件告警噪音大，单独降噪；其余全局选项（/utf-8 /MP）照常继承
    target_compile_options(open62541 PRIVATE /W0)
endif()

# WIN32 架构所需系统库（socket / 信号量 / 网卡枚举）
target_link_libraries(open62541 PUBLIC ws2_32 advapi32 iphlpapi)

set_target_properties(open62541 PROPERTIES FOLDER third_party)
