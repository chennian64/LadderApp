// motion 模块统一错误码（MC_* FB 的 ErrorID:WORD 与装载期/运行期内部错误共用同一张表）。
// 0 = 无错；非 0 码逐条注释触发条件，供 FB ST 体经 __MC_GET_I 读出后锁存到 ErrorID，
// 也供 RuntimeEngine/编辑器日志区分命令层/规划层/总线层错误。
// 码值稳定后不得复用（新错误追加在末尾），ErrorID 是 WORD 故上限 65535。
#pragma once

#include <cstdint>

namespace ladderapp {
namespace motion {

enum class ErrorId : std::uint16_t {
    None = 0,                // 无错误

    // ---- 参数与配置类（命令当周期拒绝，不下发后端）----
    InvalidParameter = 1,    // 参数非法：负速度/NaN/无穷/方向枚举越界等
    ScaleInvalid = 2,        // 轴缩放非法：countsPerUnit Num/Den 非正（装载期应已拒绝，运行期再防御）
    Overflow = 3,            // 工程单位换算 counts 后超出整型/CSP(int32) 量程
    OverrideOutOfRange = 4,  // SetOverride 倍率不在 0..1
    BufferModeInvalid = 5,   // BufferMode 非 0(Aborting)/1(Buffered)

    // ---- 轴/状态机类 ----
    AxisOutOfRange = 10,     // 轴号越界（未配置的轴）
    AxisDisabled = 11,       // 轴未使能（Disabled/ErrorDisabled）时接运动命令
    AxisErrorActive = 12,    // 轴处于 ErrorDisabled，需先 MC_Reset
    AxisLocked = 13,         // MC_Stop Execute 保持期锁定，拒绝其他运动 FB
    InvalidState = 14,       // 当前 PLCopen 状态不允许该命令（除上面更具体的情况外）
    DirectionConflict = 15,  // MC_Jog 正反向同时 TRUE，或方向互斥冲突

    // ---- 仲裁/占用类 ----
    BufferConflict = 20,     // 缓冲排队冲突（Buffered 命令在不允许排队的命令后，如 Stop）
    GroupConflict = 21,      // 轴已属于轴组：单轴 FB 被拒；或组未使能/已停用时接组运动
    AxisNotInGroup = 22,     // 组命令引用的成员轴不在该组
    GearCamOccupied = 23,    // 从轴已被另一个主从关系占用，或已在组中不可建主从
    RatioInvalid = 24,       // 齿轮 RatioDenominator 为 0 或速比非法

    // ---- 轴组几何/规划类 ----
    GroupConfigInvalid = 30, // 组配置非法：成员 0 个或 >8、重复、轴号越界
    PlaneInsufficient = 31,  // 圆弧平面不足 2 轴（圆弧限组内前两轴）
    CircularGeometry = 32,   // 圆弧几何非法：圆心=起点、辅助点三点共线/重合

    // ---- 凸轮表类 ----
    CamTableMissing = 40,    // TableNumber 对应的工程凸轮表不存在
    CamTableInvalid = 41,    // 凸轮表非法：<2 点或主轴位置非严格单调

    // ---- 后端/总线类 ----
    BackendUnavailable = 50, // 后端未 Up（EtherCAT 未连接）或轴未映射从站
    DriveFault = 51,         // 驱动器故障字置位（CiA402 fault），需复位
    SdoFailed = 52,          // SDO 读写失败（超时/中止码/对象不存在）
    ProbeUnsupported = 53,   // 驱动器不支持触摸探针（0x60B9/0x60BA 缺失）
    ProbeNotArmed = 54,      // 探针未布防时查询/撤防
    CspModeFailed = 55,      // CSP(mode 8) 切换/使能序列失败
    FollowingError = 56,     // 实际反馈与指令位置偏差超过允许跟随误差阈值
};

// 错误码原始 WORD 值（FB ErrorID 与日志统一走这里，避免散落 static_cast）。
constexpr std::uint16_t ErrorCode(ErrorId e) noexcept {
    return static_cast<std::uint16_t>(e);
}

}  // namespace motion
}  // namespace ladderapp
