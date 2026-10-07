// 运动后端接口（FR-9/FR-11/FR-12）：motion 层（supervisor/规划器）与具体总线
// 实现之间的接缝。所有几何量单位均为 counts/counts-per-sec（motion 层在调用前
// 已按 AxisScale 完成工程单位换算），后端不得再做单位换算。
// 实现方：
//   - runtime 真机：EtherCatMotionBackend（EtherCatBridge + SOEM，CSP mode 8）
//   - runtime --fake / 编辑器仿真：FakeMotionBackend（按基周期积分）
// 约定：所有方法不得在失败时抛异常；未 Up/未使能等返回 BackendResult{error}。
// 阻塞性总线往返只允许在 RuntimeEngine 变量锁外被调用（FR-10）。
#pragma once

#include <cstdint>

#include "ladderapp/motion/ErrorIds.hpp"
#include "ladderapp/motion/MotionTypes.hpp"

namespace ladderapp {
namespace motion {

// 后端动作统一返回：error==None 表示后端已接受；value 给需要立即整数值的动作
//（SDO 读另用出参；保留字段供后续扩展）。
struct BackendResult {
    ErrorId error = ErrorId::None;
    std::int64_t value = 0;

    bool ok() const noexcept { return error == ErrorId::None; }
};

// 点位运动（绝对/相对梯形曲线；对应 CiA402 profile position mode 1 或 CSP 目标流）。
struct ProfileMoveReq {
    McAxisId axis = -1;
    std::int64_t targetCounts = 0;        // 绝对目标或相对位移（relative=true）
    std::int64_t velocityCountsPerSec = 0;
    std::int64_t accelCountsPerSec2 = 0;
    std::int64_t decelCountsPerSec2 = 0;
    bool relative = false;
    int direction = 0;                    // 0=最短 1=正向 2=负向 3=当前方向
};

// 速度模式（MoveVelocity / Jog 共用；方向由带符号速度或 direction 指定）。
struct VelocityMoveReq {
    McAxisId axis = -1;
    std::int64_t velocityCountsPerSec = 0;  // 带符号；Jog 正/反由正负号区分
    std::int64_t accelCountsPerSec2 = 0;
    std::int64_t decelCountsPerSec2 = 0;
};

// 回零（HomingMode 透传驱动器 0x6098 method；positionCounts = 回零完成坐标）。
struct HomeReq {
    McAxisId axis = -1;
    std::int64_t positionCounts = 0;
    int method = 1;
};

class IMotionBackend {
public:
    virtual ~IMotionBackend() = default;

    // 总线/后端是否就绪（未 Up 时动作返回 BackendUnavailable，fake 恒 true）。
    virtual bool IsUp() const = 0;

    // ---- CiA402 状态机/使能 ----
    // MC_Power：enablePositive/Negative 两个方向的运动许可（缺省均 true）。
    virtual BackendResult Enable(McAxisId axis, bool enablePositive,
                                 bool enableNegative) = 0;
    virtual BackendResult Disable(McAxisId axis) = 0;
    // 故障复位（controlword 0x80 序列）。
    virtual BackendResult Reset(McAxisId axis) = 0;

    // ---- 停止 ----
    // MC_Stop：按给定减速度停并由 motion 层保持锁定。
    virtual BackendResult Stop(McAxisId axis, std::int64_t decelCountsPerSec2) = 0;
    // MC_Halt：后端只负责减速到 0，不锁定（可被新命令接管）。
    virtual BackendResult HaltRaw(McAxisId axis) = 0;

    // ---- 运动命令 ----
    virtual BackendResult Home(const HomeReq& req) = 0;
    virtual BackendResult ProfileMove(const ProfileMoveReq& req) = 0;
    virtual BackendResult VelMove(const VelocityMoveReq& req) = 0;
    // MC_SetPosition：只改坐标基准（软件偏移，并尽力 SDO 写 0x607C），不产生运动。
    virtual BackendResult SetPosOffset(McAxisId axis, std::int64_t offsetCounts) = 0;

    // ---- SDO 参数访问（ParameterNumber 打包规则见 FR-6/Task 9：
    //      bits16..31=index、bits0..7=subIndex、bits8..15 编码 size 1/2/4）----
    virtual BackendResult SdoRead(McAxisId axis, std::uint32_t parameterNumber,
                                  int sizeBytes, std::int64_t& value) = 0;
    virtual BackendResult SdoWrite(McAxisId axis, std::uint32_t parameterNumber,
                                   int sizeBytes, std::int64_t value) = 0;

    // ---- 触摸探针（0x60B9 控制/状态 + 0x60BA 锁存位置）----
    // risingEdge: true=上升沿触发(false=下降沿)；onlyMeasure: true 不驱动实际运动。
    virtual BackendResult ProbeArm(McAxisId axis, bool risingEdge,
                                   bool onlyMeasure) = 0;
    virtual BackendResult ProbeAbort(McAxisId axis) = 0;
    // 布防期间 supervisor 每拍轮询：triggered=TRUE 时 latchCounts 为硬件锁存位置
    // （counts，supervisor 负责换算工程单位并只在首次触发时收口）。
    virtual BackendResult ProbePoll(McAxisId axis, bool& triggered,
                                    std::int64_t& latchCounts) = 0;

    // ---- CSP（CiA402 mode 8）周期位置流：组/主从与单轴逐拍目标走此通道 ----
    virtual BackendResult CspEnable(McAxisId axis, bool enabled) = 0;
    // 写入下一拍绝对目标位置（counts，PDO 0x607A，int32 量程）。
    virtual BackendResult CspSetTarget(McAxisId axis, std::int32_t targetCounts) = 0;
};

}  // namespace motion
}  // namespace ladderapp
