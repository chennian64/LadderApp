add_library(common STATIC
    src/IrModel.cpp
    src/DirectAddr.cpp      # IEC 直接寻址解码与字节区间重叠判定
    src/IecLib.cpp
    src/McIecLib.cpp        # MC_* 运动控制 FB 内置库（13 个点对点 FB 的 ST 源码，FR-8）
    src/IecExtLib.cpp   # 扩展指令库（日期时间/字符串/队列/格雷码/监视/波形/滤波/PID/表格/文件/SysHC；BCD 走原生转换族）
    src/IoBoard.cpp         # I/O 板抽象 + 虚拟板（%I/%Q 映像的对面）
    src/LocalHsioSim.cpp    # 本地高速IO 运行期仿真（HSC 计沿 / PWM 波形 / 停机输出）
    src/TimeText.cpp        # 日期时间族的文本↔值（词法层与运行期共用一份）
    src/ExprEval.cpp        # 表达式求值（监视表与报警 Deactivation 共用的唯一实现）
    src/ProjectDoc.cpp
    src/DeviceRepository.cpp  # 设备存储库（内置 + 已安装的 .lddev 设备描述）
    src/LibraryDoc.cpp   # 库（.ldlib）读写与"导入工程"合并逻辑（库管理器 backend）
    src/LibraryRepository.cpp  # 库存储库（本机 .ldlib 安装/列表/卸载，仿设备存储库）
    src/LibraryVersion.cpp  # 库版本约束 + 依赖闭包/环检测（纯逻辑；判据 library_version_test）
    src/StDecl.cpp
    src/StLink.cpp
    src/StInclude.cpp        # ST 源文本的 {#include "file"} 展开（含行号映射）
    src/DeviceProtocol.cpp   # LA1 设备通信协议（runtime <-> 上位机共用）
    src/Sha256.cpp           # SHA-256 / HMAC / PBKDF2（口令派生用；判据是官方测试向量）
    src/AccessControl.cpp    # 设备侧用户与组 + 权限位（判据 access_control_test）
    src/ProjectCrypto.cpp    # 工程口令保护与认证加密信封（对齐 §4.2）
    src/XmlLite.cpp          # 零依赖极简 XML 读写（IEC 61131-10 PLCopen 导入导出的基座）
)

target_include_directories(common PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/third_party   # 供 #include <nlohmann/json.hpp>
)
