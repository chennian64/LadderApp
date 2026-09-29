// AxisSupervisor：单轴 PLCopen 状态机 + 命令仲裁台账 + 梯形轨迹（FR-9/FR-18）。
//
// 使用模型（runtime 锁外、编辑器仿真同构）：
//   每周期：FB 体在 irvm 锁内经 MotionHost 投递的 McCommand 被适配成本类的
//   Submit*/SetPower/SetJog（边沿/电平语义见各方法注释）→ Update(dt) 推进轨迹、
//   仲裁与后端动作 → FB 经票据查询 PollCommand（事件脉冲）与 GetI/GetR（状态字/
//   反馈位置）刷新输出。所有几何量为工程单位 LREAL，下发后端前才换算 counts。
#pragma once

#include <cstdint>
#include <deque>
#include <unordered_map>
#include <vector>

#include "ladderapp/motion/ErrorIds.hpp"
#include "ladderapp/motion/IMotionBackend.hpp"
#include "ladderapp/motion/MotionTypes.hpp"
#include "ladderapp/motion/Trajectory.hpp"
#include "ladderapp/motion/UnitScale.hpp"

namespace ladderapp {
namespace motion {

// PLCopen 轴状态。SynchronizedMotion 预留给凸轮/齿轮（Task 16）。
enum class AxisState : int {
    Disabled = 0,
    ErrorDisabled = 1,
    Standby = 2,
    Homing = 3,
    DiscreteMotion = 4,
    ContinuousMotion = 5,
    Stopping = 6,
    SynchronizedMotion = 7,
};

enum class MoveKind {
    Absolute,        // MC_MoveAbsolute
    Relative,        // MC_MoveRelative
    Additive,        // MC_MoveAdditive
    SuperImposed,    // MC_MoveSuperImposed
    Velocity,        // MC_MoveVelocity（Done 由 inVelocity 表达）
    Home,            // MC_Home
    SetPosition,     // MC_SetPosition（不产生运动）
};

struct MoveRequest {
    MoveKind kind = MoveKind::Absolute;
    double position = 0.0;      // 绝对目标/相对位移/Home 完成坐标/SetPosition 值
    double velocity = 0.0;      // 正幅值（方向由 direction/位移符号定；Velocity 用带符号？见下）
    double accel = 0.0;
    double decel = 0.0;
    double jerk = 0.0;          // 保留字段：不影响梯形曲线
    int direction = 0;          // 0=最短 1=正 2=负 3=当前（旋转轴用，本版直线轴按位移方向）
    int bufferMode = 0;         // 0=Aborting 1=Buffered（仅支持这两值）
    int mode = 0;               // SetPosition: 0=相对偏移 1=绝对设置；Home: homing method
};

// 票据状态（FB 输出的运动层真相源）：
//   busy/active/inVelocity/error 为电平；done/aborted 为单拍事件脉冲
//   （PollCommand 读后即清，FB 体在 ST 内按 FR-18 自行锁存 Done/CommandAborted）。
struct CommandStatus {
    bool busy = false;
    bool active = false;
    bool inVelocity = false;
    bool error = false;
    ErrorId errorId = ErrorId::None;
    bool DonePulse() const { return donePulse; }
    bool AbortedPulse() const { return abortedPulse; }

    bool donePulse = false;     // 轮询读出口（PollCommand 读后清）
    bool abortedPulse = false;
};

// MC_ReadStatus 状态位（StatusWord 位序即 FB 输出顺序）。
enum StatusBit : unsigned {
    kStatError = 1u << 0,
    kStatDisabled = 1u << 1,
    kStatStopping = 1u << 2,
    kStatHoming = 1u << 3,
    kStatConstantVelocity = 1u << 4,
    kStatAccelerating = 1u << 5,
    kStatDecelerating = 1u << 6,
    kStatStandStill = 1u << 7,
    kStatDiscreteMotion = 1u << 8,
    kStatContinuousMotion = 1u << 9,
    kStatSynchronizedMotion = 1u << 10,
};

// GET_I/GET_R selector 命名空间（Task 7 __MC_GET_I/R 直接映射）。
enum FeedbackSelector : int {
    kSelState = 0,        // AxisState 原始枚举
    kSelStatusWord = 1,   // MC_ReadStatus 位包
    kSelErrorId = 2,      // 轴错误码
    kSelEnabled = 3,      // 使能电平（MC_Power.Status 等价）
    kSelInVelocity = 4,   // 巡航到达
    kSelRPosition = 100,  // GET_R：实际位置（工程单位）
    kSelRVelocity = 101,  // GET_R：实际速度（工程单位/s）
    kSelRProbePos = 102,  // GET_R：探针锁存位置（Task 8）
};

class AxisSupervisor {
public:
    AxisSupervisor(McAxisId id, AxisMotionConfig config);

    McAxisId Id() const { return id_; }
    const AxisScale& Scale() const { return config_.scale; }

    // 后端可为 nullptr（纯规划单测/无后端仿真）；接入后动作经后端下发。
    void AttachBackend(IMotionBackend* backend) { backend_ = backend; }

    // ---- 电平类命令（每周期调用）----
    // MC_Power：enable=FALSE 失能并中止全部命令；enPos/enNeg 两方向许可。
    void SetPower(bool enable, bool enablePositive = true,
                  bool enableNegative = true);
    // MC_Jog：fwd/back 同时 TRUE 为冲突，进入 ErrorDisabled(DirectionConflict)。
    void SetJog(bool forward, bool backward, double velocity,
                double accel, double decel);

    // ---- 边沿类命令（FB 体已判定上升沿；返回 >0 票据，<=0 拒绝且 err 填码）----
    int Submit(const MoveRequest& req, ErrorId& err);
    int SubmitStop(double decel, ErrorId& err);
    int SubmitHalt(ErrorId& err);
    int SubmitReset(ErrorId& err);

    // Stop 锁定在 Execute 下降沿由 FB 体调用解除（MC_Halt 无锁）。
    void ReleaseStop();
    // FB Execute 下降沿：终结票据记录（Done/CommandAborted 已无需再保持查询）。
    void ReleaseCommand(int ticket);

    // ---- 回零异步完成（真实后端）；无后端时 Update 内立即完成 ----
    void NotifyHomingComplete(bool success, ErrorId e = ErrorId::None);

    // 真实驱动器反馈注入（每拍由 runtime 调；不调用则用理想指令轨迹作反馈）。
    void SetExternalFeedback(double posUnits, double velUnits);

    // ---- 周期推进 ----
    void Update(double dt);

    // ---- 查询 ----
    AxisState State() const { return state_; }
    bool Enabled() const { return state_ != AxisState::Disabled &&
                                  state_ != AxisState::ErrorDisabled; }
    bool PowerRequested() const { return powerOn_; }
    double ActualPosition() const { return pos_; }
    double ActualVelocity() const { return vel_; }
    ErrorId AxisError() const { return axisError_; }
    unsigned StatusWord() const;

    // 票据轮询（done/aborted 脉冲读后清；电平位保持）。
    CommandStatus PollCommand(int ticket);

    // selector 编码的票据查询：sel 由 TicketSelector 编码；非票据 selector 走状态。
    // 非 const：票据脉冲随读清。
    std::int64_t GetI(int selector);
    double GetR(int selector) const;

    // 票据字段编码进 selector（保持 __MC_GET_I(axisId, selector) 两参形态）：
    //   bit14 = 票据区标志 0x4000；bits3..13 = ticket(0..2047)；bits0..2 = 字段。
    static constexpr int kTicketSelBase = 0x4000;
    enum TicketField : int {
        kTfBusy = 0, kTfActive = 1, kTfDone = 2, kTfAborted = 3,
        kTfError = 4, kTfInVelocity = 5, kTfErrorId = 6,
        // 单次读取的打包状态（一次 PollCommand 取走脉冲，FB 体每拍只读一次再拆位）：
        // bit0 busy / bit1 active / bit2 donePulse / bit3 abortedPulse /
        // bit4 error / bit5 inVelocity。
        kTfPacked = 7,
    };
    static int TicketSelector(int ticket, TicketField field);
    static bool DecodeTicketSelector(int selector, int& ticket, TicketField& field);

private:
    struct CmdRec {
        int ticket = 0;
        MoveKind kind = MoveKind::Absolute;
        bool busy = false;
        bool active = false;
        bool inVelocity = false;
        bool error = false;
        bool donePulse = false;
        bool abortedPulse = false;
        ErrorId errorId = ErrorId::None;
    };

    struct QueuedCmd {
        int ticket = 0;
        MoveRequest req;
        double targetAbs = 0.0;   // 入队时已解析的绝对目标
    };

    int NewTicket() { return ++nextTicket_; }
    CmdRec& Rec(int ticket);
    CmdRec* FindRec(int ticket);
    void PruneLedger();

    bool ValidateMove(const MoveRequest& req, ErrorId& err) const;
    int AllocTicketFor(const MoveRequest& req);
    int StartFinite(const MoveRequest& req, double targetAbs);
    void StartQueued(const QueuedCmd& q);
    void AbortActive();                     // 中止在动+清空排队（脉冲）
    void AbortTicket(int ticket, ErrorId e);
    void EnterError(ErrorId e);
    void ShiftCoordinates(double delta);
    void StartBraking(int ticket, bool isStop, double decel);
    void FinishActiveDone();       // 主轨迹到位：Done 脉冲 + 排队接续
    void EmitProfileMove(bool relative, double targetAbs,
                         double vel, double acc, double dec, int dir);
    double ChainEnd() const;       // 在动/排队链的最终绝对目标（无则当前位置）

    McAxisId id_;
    AxisMotionConfig config_;
    IMotionBackend* backend_ = nullptr;

    AxisState state_ = AxisState::Disabled;
    ErrorId axisError_ = ErrorId::None;
    bool powerOn_ = false;
    bool powerEnPos_ = true;     // 最近一次 SetPower 两方向许可（Reset 后自动重新使能用）
    bool powerEnNeg_ = true;
    bool stopLocked_ = false;

    // 登记即完成命令（SetPosition/Reset）的 Done 事件延迟到本周期 Update 发出
    std::vector<int> instantDone_;

    // 轨迹与台账
    std::unordered_map<int, CmdRec> ledger_;
    int nextTicket_ = 0;
    int activeTicket_ = -1;        // 主轨迹票据（离散/速度；Stop/Halt 单独持票）
    int stopTicket_ = -1;
    int haltTicket_ = -1;
    std::deque<QueuedCmd> queue_;

    TrapezoidProfile prof_;
    double age_ = 0.0;
    double profVmax_ = 0.0, profA_ = 0.0, profD_ = 0.0;
    bool activeFinite_ = false;    // activeTicket_ 的主轨迹是否有限定位

    // SuperImposed 叠加层
    int superTicket_ = -1;
    TrapezoidProfile super_;
    double superAge_ = 0.0;
    bool superRunning_ = false;
    double superHold_ = 0.0;

    // Jog 电平
    bool jogWanted_ = false, jogFwd_ = false;
    double jogVel_ = 0.0, jogA_ = 0.0, jogD_ = 0.0;
    bool jogActive_ = false;       // 当前巡航/减速由 Jog 电平发起

    // Home 异步
    int homeTicket_ = -1;
    bool homingWaitBackend_ = false;
    double homePosition_ = 0.0;

    // 反馈
    double pos_ = 0.0, vel_ = 0.0;
    bool extFeedback_ = false;
    double extPos_ = 0.0, extVel_ = 0.0;
};

}  // namespace motion
}  // namespace ladderapp
