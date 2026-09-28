add_library(common STATIC
    src/IrModel.cpp
    src/DirectAddr.cpp      # IEC 直接寻址解码与字节区间重叠判定
    src/IecLib.cpp
    src/IoBoard.cpp         # I/O 板抽象 + 虚拟板（%I/%Q 映像的对面）
    src/TimeText.cpp        # 日期时间族的文本↔值（词法层与运行期共用一份）
    src/ProjectDoc.cpp
    src/LibraryDoc.cpp   # 库（.ldlib）读写与"导入工程"合并逻辑（库管理器 backend）
    src/StDecl.cpp
    src/StLink.cpp
    src/StInclude.cpp        # ST 源文本的 {#include "file"} 展开（含行号映射）
    src/DeviceProtocol.cpp   # LA1 设备通信协议（runtime <-> 上位机共用）
)

target_include_directories(common PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/third_party   # 供 #include <nlohmann/json.hpp>
)
