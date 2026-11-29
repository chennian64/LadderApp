#include "ladderapp/motion/AxisSupervisor.hpp"

#include <algorithm>
#include <cmath>

namespace ladderapp {
namespace motion {

namespace {
constexpr double kEps = 1e-9;
constexpr size_t kLedgerCap = 128;

bool BadFinite(double v) { return std::isnan(v) || std::isinf(v); }
}  // namespace

AxisSupervisor::AxisSupervisor(McAxisId id, AxisMotionConfig config)
    : id_(id), config_(std::move(config)) {}

// ---- 台账 ------------------------------------------------------------------

AxisSupervisor::CmdRec& AxisSupervisor::Rec(int ticket) {
    auto it = ledger_.find(ticket);
    if (it == ledger_.end()) {
        it = ledger_.emplace(ticket, CmdRec{}).first;
        it->second.ticket = ticket;
    }
    return it->second;
}

AxisSupervisor::CmdRec* AxisSupervisor::FindRec(int ticket) {
    auto it = ledger_.find(ticket);
    return it == ledger_.end() ? nullptr : &it->second;
}

void AxisSupervisor::PruneLedger() {
    if (ledger_.size() <= kLedgerCap) return;
    // 先收可回收的：已终结、脉冲已被读走、非错误锁存；票据号最小的最旧。
    std::vector<int> dead;
    for (auto& kv : ledger_) {
        CmdRec& r = kv.second;
        if (!r.busy && !r.active && !r.donePulse && !r.abortedPulse && !r.error)
            dead.push_back(kv.first);
    }
    std::sort(dead.begin(), dead.end());
    for (size_t i = 0; i + kLedgerCap < ledger_.size() && i < dead.size(); ++i)
        ledger_.erase(dead[i]);
}

void AxisSupervisor::AbortTicket(int ticket, ErrorId /*e*/) {
    CmdRec* r = FindRec(ticket);
    if (!r) return;
    r->busy = false;
    r->active = false;
    r->inVelocity = false;
    r->abortedPulse = true;   // 中止不是错误：无 ErrorID
}

bool AxisSupervisor::DirectionAllowed(double dir) const {
    if (dir > kEps) return powerEnPos_;
    if (dir < -kEps) return powerEnNeg_;
    return true;
}

void AxisSupervisor::EnterError(ErrorId e) {
    state_ = AxisState::ErrorDisabled;
    axisError_ = e;
    stopLocked_ = false;
    jogWanted_ = jogActive_ = false;
    activeTicket_ = -1;
    activeFinite_ = false;
    stopTicket_ = haltTicket_ = homeTicket_ = superTicket_ = -1;
    superRunning_ = false;
    homingWaitBackend_ = false;
    probeArmed_ = false;
    probeWaitBackend_ = false;
    probeTicket_ = -1;
    queue_.clear();
    age_ = 0.0;
    vel_ = 0.0;
    for (auto& kv : ledger_) {
        CmdRec& r = kv.second;
        if (r.busy || r.active || r.inVelocity) {
            r.busy = r.active = r.inVelocity = false;
            r.error = true;
            r.errorId = e;
        }
    }
    if (backend_) {
        const double decel = profD_ > 0.0 ? profD_ : 1.0;
        auto d = AccelToCounts(decel, config_.scale);
        backend_->Stop(id_, d.ok ? d.value : 0);
        backend_->Disable(id_);
    }
}

// ---- 后端动作下发（工程单位 -> counts 在这一层完成）------------------------

void AxisSupervisor::EmitProfileMove(bool relative, double targetAbs,
                                     double vel, double acc, double dec,
                                     int dir) {
    if (!backend_) return;
    ProfileMoveReq req;
    req.axis = id_;
    auto t = PositionToCounts(targetAbs, config_.scale);
    auto v = VelocityToCounts(vel, config_.scale);
    auto a = AccelToCounts(acc, config_.scale);
    auto d = AccelToCounts(dec, config_.scale);
    if (!t.ok || !v.ok || !a.ok || !d.ok) {
        EnterError(ErrorId::Overflow);
        return;
    }
    req.targetCounts = t.value;
    req.velocityCountsPerSec = v.value;
    req.accelCountsPerSec2 = a.value;
    req.decelCountsPerSec2 = d.value;
    req.relative = relative;
    req.direction = dir;
    BackendResult r = backend_->ProfileMove(req);
    if (!r.ok()) EnterError(r.error);
}

// ---- 电平命令 --------------------------------------------------------------

void AxisSupervisor::SetPower(bool enable, bool enablePositive,
                              bool enableNegative) {
    powerEnPos_ = enablePositive;
    powerEnNeg_ = enableNegative;
    if (enable == powerOn_ && !(enable && state_ == AxisState::Disabled)) {
        // 电平未变（ErrorDisabled 下重复 TRUE 不动作，需先 Reset）。
        return;
    }
    if (enable) {
        if (state_ == AxisState::ErrorDisabled) return;  // 需先 MC_Reset
        if (backend_) {
            BackendResult r = backend_->Enable(id_, enablePositive, enableNegative);
            if (!r.ok()) { EnterError(r.error); return; }
        }
        powerOn_ = true;
        if (state_ == AxisState::Disabled) {
            state_ = AxisState::Standby;
            pos_ = extFeedback_ ? extPos_ : 0.0;  // 有外部反馈时以当前实际位置初始化，避免跳变
            vel_ = 0.0;
        }
    } else {
        if (!powerOn_ && state_ == AxisState::Disabled) return;
        // 失能：中止在动与排队命令（CommandAborted 脉冲），状态回 Disabled。
        if (activeTicket_ >= 0) AbortTicket(activeTicket_, ErrorId::None);
        for (auto& q : queue_) AbortTicket(q.ticket, ErrorId::None);
        if (superTicket_ >= 0 && superTicket_ != activeTicket_)
            AbortTicket(superTicket_, ErrorId::None);
        if (probeTicket_ >= 0) AbortTicket(probeTicket_, ErrorId::None);
        probeArmed_ = false;
        probeWaitBackend_ = false;
        probeTicket_ = -1;
        queue_.clear();
        activeTicket_ = -1;
        activeFinite_ = false;
        superTicket_ = -1;
        superRunning_ = false;
        stopTicket_ = haltTicket_ = homeTicket_ = -1;
        stopLocked_ = false;
        jogWanted_ = jogActive_ = false;
        homingWaitBackend_ = false;
        age_ = 0.0;
        vel_ = 0.0;
        state_ = AxisState::Disabled;
        powerOn_ = false;
        if (backend_) backend_->Disable(id_);
    }
}

void AxisSupervisor::SetJog(bool forward, bool backward, double velocity,
                            double accel, double decel) {
    if (forward && backward) {
        EnterError(ErrorId::DirectionConflict);
        jogWanted_ = false;
        return;
    }
    if (forward || backward) {
        if ((forward && !powerEnPos_) || (backward && !powerEnNeg_)) {
            EnterError(ErrorId::DirectionConflict);
            jogWanted_ = false;
            return;
        }
        if (BadFinite(velocity) || BadFinite(accel) || BadFinite(decel) ||
            velocity <= 0.0 || accel <= 0.0 || decel <= 0.0) {
            EnterError(ErrorId::InvalidParameter);
            jogWanted_ = false;
            return;
        }
    }
    jogWanted_ = forward || backward;
    jogFwd_ = forward;
    jogVel_ = velocity;
    jogA_ = accel;
    jogD_ = decel;
}

// ---- 参数校验与提交 --------------------------------------------------------

bool AxisSupervisor::ValidateMove(const MoveRequest& req, ErrorId& err) const {
    if (BadFinite(req.position) || BadFinite(req.velocity) ||
        BadFinite(req.accel) || BadFinite(req.decel) || BadFinite(req.jerk)) {
        err = ErrorId::InvalidParameter;
        return false;
    }
    if (req.direction < 0 || req.direction > 3) {
        err = ErrorId::InvalidParameter;
        return false;
    }
    if (req.bufferMode != 0 && req.bufferMode != 1) {
        err = ErrorId::BufferModeInvalid;
        return false;
    }
    if (req.kind == MoveKind::SetPosition) {
        if (req.mode != 0 && req.mode != 1) {
            err = ErrorId::InvalidParameter;
            return false;
        }
        return true;   // SetPosition 不校验运动参数
    }
    if (req.kind == MoveKind::Home) {
        if (req.accel < 0.0 || req.decel < 0.0) {
            err = ErrorId::InvalidParameter;
            return false;
        }
        return true;
    }
    // 运动命令：速度/加减速度必须为正幅值（方向由 direction/位移符号表达）。
    if (req.velocity <= 0.0 || req.accel <= 0.0 || req.decel <= 0.0) {
        err = ErrorId::InvalidParameter;
        return false;
    }
    return true;
}

double AxisSupervisor::ChainEnd() const {
    if (!queue_.empty()) return queue_.back().targetAbs;
    if (activeTicket_ >= 0) return prof_.EndPosition();
    return pos_;
}

int AxisSupervisor::AllocTicketFor(const MoveRequest& req) {
    int t = NewTicket();
    CmdRec& r = Rec(t);
    r.kind = req.kind;
    r.busy = true;
    PruneLedger();
    return t;
}

int AxisSupervisor::StartFinite(const MoveRequest& req, double targetAbs) {
    int ticket = AllocTicketFor(req);
    prof_.Start(pos_, vel_, targetAbs - pos_, req.velocity, req.accel, req.decel);
    age_ = 0.0;
    profVmax_ = req.velocity;
    profA_ = req.accel;
    profD_ = req.decel;
    activeTicket_ = ticket;
    activeFinite_ = true;
    state_ = AxisState::DiscreteMotion;
    CmdRec& r = Rec(ticket);
    r.active = true;
    int dir = (targetAbs >= pos_) ? 1 : 2;
    EmitProfileMove(/*relative=*/false, targetAbs, req.velocity, req.accel,
                    req.decel, dir);
    return ticket;
}

void AxisSupervisor::StartQueued(const QueuedCmd& q) {
    prof_.Start(pos_, vel_, q.targetAbs - pos_, q.req.velocity, q.req.accel,
                q.req.decel);
    age_ = 0.0;
    profVmax_ = q.req.velocity;
    profA_ = q.req.accel;
    profD_ = q.req.decel;
    activeTicket_ = q.ticket;
    activeFinite_ = true;
    state_ = AxisState::DiscreteMotion;
    CmdRec* r = FindRec(q.ticket);
    if (r) r->active = true;
    int dir = (q.targetAbs >= pos_) ? 1 : 2;
    EmitProfileMove(/*relative=*/false, q.targetAbs, q.req.velocity,
                    q.req.accel, q.req.decel, dir);
}

void AxisSupervisor::AbortActive() {
    if (activeTicket_ >= 0) {
        AbortTicket(activeTicket_, ErrorId::None);
        activeTicket_ = -1;
        activeFinite_ = false;
    }
    for (auto& q : queue_) AbortTicket(q.ticket, ErrorId::None);
    queue_.clear();
    if (superRunning_ || (superTicket_ >= 0 && superTicket_ != activeTicket_)) {
        AbortTicket(superTicket_, ErrorId::None);
        superTicket_ = -1;
        superRunning_ = false;
    }
    jogActive_ = false;
}

void AxisSupervisor::StartBraking(int ticket, bool /*isStop*/, double decel) {
    // 制动距离带符号：sign(v)*v²/(2dec)；v≈0 时零距离立即停。
    const double dist = (std::fabs(vel_) > kEps)
                            ? (vel_ >= 0 ? 1.0 : -1.0) * vel_ * vel_ / (2.0 * decel)
                            : 0.0;
    prof_.Start(pos_, vel_, dist, std::max(std::fabs(vel_), decel), decel, decel);
    age_ = 0.0;
    profVmax_ = std::fabs(vel_);
    profA_ = profD_ = decel;
    activeFinite_ = true;
    state_ = AxisState::Stopping;
    (void)ticket;
}

void AxisSupervisor::ShiftCoordinates(double delta) {
    pos_ += delta;
    prof_.ShiftWorld(delta);
    for (auto& q : queue_) q.targetAbs += delta;
    if (backend_) {
        auto c = PositionToCounts(delta, config_.scale);
        if (c.ok) backend_->SetPosOffset(id_, c.value);
    }
}

int AxisSupervisor::Submit(const MoveRequest& req, ErrorId& err) {
    if (!ValidateMove(req, err)) return -1;
    if (state_ == AxisState::ErrorDisabled) { err = ErrorId::AxisErrorActive; return -1; }
    if (state_ == AxisState::Disabled) { err = ErrorId::AxisDisabled; return -1; }
    if (stopLocked_) { err = ErrorId::AxisLocked; return -1; }

    // ---- MC_SetPosition：不产生运动，只改坐标基准 ----
    if (req.kind == MoveKind::SetPosition) {
        int ticket = AllocTicketFor(req);
        const double delta = (req.mode == 1) ? req.position - pos_ : req.position;
        ShiftCoordinates(delta);   // 内部已按 counts 尽力下发 SetPosOffset
        // 同一周期登记即完成：Done 事件在紧随的 Update 发出。
        instantDone_.push_back(ticket);
        return ticket;
    }

    // ---- MC_Home ----
    if (req.kind == MoveKind::Home) {
        if (req.bufferMode == 1) { err = ErrorId::BufferConflict; return -1; }
        int ticket = AllocTicketFor(req);
        AbortActive();
        homeTicket_ = ticket;
        state_ = AxisState::Homing;
        homePosition_ = req.position;
        if (backend_) {
            HomeReq h;
            h.axis = id_;
            h.method = req.mode;
            auto pc = PositionToCounts(req.position, config_.scale);
            h.positionCounts = pc.ok ? pc.value : 0;
            BackendResult r = backend_->Home(h);
            if (!r.ok()) {
                CmdRec* r0 = FindRec(ticket);
                if (r0) { r0->busy = false; r0->error = true; r0->errorId = r.error; }
                homeTicket_ = -1;
                EnterError(r.error);
                return -1;
            }
            homingWaitBackend_ = true;   // 等 NotifyHomingComplete
        }
        return ticket;
    }

    // ---- MC_MoveVelocity：无限巡航（Buffered 不支持）----
    if (req.kind == MoveKind::Velocity) {
        if (req.bufferMode == 1) { err = ErrorId::BufferConflict; return -1; }
        const double sign = (req.direction == 2) ? -1.0 : 1.0;
        if (!DirectionAllowed(sign)) { err = ErrorId::DirectionConflict; return -1; }
        int ticket = AllocTicketFor(req);
        AbortActive();
        const double vc = sign * req.velocity;
        prof_.StartCruise(pos_, vel_, vc, req.accel);
        age_ = 0.0;
        profVmax_ = req.velocity;
        profA_ = req.accel;
        profD_ = req.decel;
        activeTicket_ = ticket;
        activeFinite_ = false;
        state_ = AxisState::ContinuousMotion;
        CmdRec& r = Rec(ticket);
        r.active = true;
        if (backend_) {
            VelocityMoveReq v;
            v.axis = id_;
            auto cv = VelocityToCounts(vc, config_.scale);
            auto a = AccelToCounts(req.accel, config_.scale);
            auto d = AccelToCounts(req.decel, config_.scale);
            if (!cv.ok || !a.ok || !d.ok) { EnterError(ErrorId::Overflow); return -1; }
            v.velocityCountsPerSec = cv.value;
            v.accelCountsPerSec2 = a.value;
            v.decelCountsPerSec2 = d.value;
            BackendResult br = backend_->VelMove(v);
            if (!br.ok()) { EnterError(br.error); return -1; }
        }
        return ticket;
    }

    // ---- MC_MoveSuperImposed ----
    if (req.kind == MoveKind::SuperImposed) {
        if (req.bufferMode == 1) { err = ErrorId::BufferConflict; return -1; }
        if (std::fabs(req.position) <= kEps) { err = ErrorId::InvalidParameter; return -1; }
        if (!DirectionAllowed(req.position)) { err = ErrorId::DirectionConflict; return -1; }
        // 无在动主命令：叠加退化为普通相对定位（票据即主命令）。
        if (activeTicket_ < 0 || !activeFinite_) {
            MoveRequest rel = req;
            rel.kind = MoveKind::Relative;
            int ticket = AllocTicketFor(req);   // 保留 SuperImposed kind 记账
            prof_.Start(pos_, vel_, req.position, req.velocity, req.accel, req.decel);
            age_ = 0.0;
            profVmax_ = req.velocity;
            profA_ = req.accel;
            profD_ = req.decel;
            activeTicket_ = ticket;
            activeFinite_ = true;
            state_ = AxisState::DiscreteMotion;
            Rec(ticket).active = true;
            EmitProfileMove(/*relative=*/true, pos_ + req.position, req.velocity,
                            req.accel, req.decel, req.position > 0 ? 1 : 2);
            return ticket;
        }
        // 在动：主轨迹目标延伸代数和（主命令 Active 保持），叠加层独立计时给 Done。
        int ticket = AllocTicketFor(req);
        superTicket_ = ticket;
        super_.Start(0.0, 0.0, req.position, req.velocity, req.accel, req.decel);
        superAge_ = 0.0;
        superRunning_ = true;
        const double newEnd = prof_.EndPosition() + req.position;
        prof_.ReplanFromHere(age_, newEnd, profVmax_, profA_, profD_);
        age_ = 0.0;
        Rec(ticket).active = true;
        return ticket;
    }

    // ---- Abs / Rel / Additive ----
    double target = req.position;
    if (req.kind == MoveKind::Relative) {
        target = (req.bufferMode == 1 ? ChainEnd() : pos_) + req.position;
    } else if (req.kind == MoveKind::Additive) {
        target = ChainEnd() + req.position;  // Abort/Buffered 都在链尾目标上叠加
    }
    const double startPos =
        (req.bufferMode == 1 && (activeTicket_ >= 0 || !queue_.empty())) ? ChainEnd() : pos_;
    if (!DirectionAllowed(target - startPos)) { err = ErrorId::DirectionConflict; return -1; }

    if (req.bufferMode == 1 && (activeTicket_ >= 0 || !queue_.empty())) {
        int ticket = AllocTicketFor(req);   // busy=TRUE, active=FALSE，排队等待
        queue_.push_back({ticket, req, target});
        return ticket;
    }

    AbortActive();
    return StartFinite(req, target);
}

int AxisSupervisor::SubmitStop(double decel, ErrorId& err) {
    if (decel <= 0.0 || BadFinite(decel)) { err = ErrorId::InvalidParameter; return -1; }
    if (state_ == AxisState::ErrorDisabled) { err = ErrorId::AxisErrorActive; return -1; }
    if (state_ == AxisState::Disabled) { err = ErrorId::AxisDisabled; return -1; }

    int ticket = NewTicket();
    CmdRec& r = Rec(ticket);
    r.kind = MoveKind::Absolute;
    r.busy = true;
    AbortActive();
    stopLocked_ = true;
    stopTicket_ = ticket;
    StartBraking(ticket, /*isStop=*/true, decel);
    if (backend_) {
        auto d = AccelToCounts(decel, config_.scale);
        BackendResult br = backend_->Stop(id_, d.ok ? d.value : 0);
        if (!br.ok()) { EnterError(br.error); return -1; }
    }
    return ticket;
}

int AxisSupervisor::SubmitHalt(ErrorId& err) {
    if (state_ == AxisState::ErrorDisabled) { err = ErrorId::AxisErrorActive; return -1; }
    if (state_ == AxisState::Disabled) { err = ErrorId::AxisDisabled; return -1; }

    int ticket = NewTicket();
    CmdRec& r = Rec(ticket);
    r.kind = MoveKind::Absolute;
    r.busy = true;
    const double decel = profD_ > 0.0 ? profD_ : 1.0;
    AbortActive();
    haltTicket_ = ticket;
    StartBraking(ticket, /*isStop=*/false, decel);
    if (backend_) {
        BackendResult br = backend_->HaltRaw(id_);
        if (!br.ok()) { EnterError(br.error); return -1; }
    }
    return ticket;
}

int AxisSupervisor::SubmitReset(ErrorId& err) {
    if (state_ != AxisState::ErrorDisabled && axisError_ == ErrorId::None) {
        // 无错可清：幂等成功（PLCopen 允许 Standby 下 Reset）。
        int ticket = NewTicket();
        CmdRec& r = Rec(ticket);
        r.busy = true;
        instantDone_.push_back(ticket);
        return ticket;
    }
    if (backend_) {
        BackendResult br = backend_->Reset(id_);
        if (!br.ok()) { err = br.error; return -1; }
    }
    int ticket = NewTicket();
    CmdRec& r = Rec(ticket);
    r.busy = true;
    axisError_ = ErrorId::None;
    // 清掉错误锁存记录。
    for (auto& kv : ledger_) {
        if (kv.second.error) {
            kv.second.error = false;
            kv.second.errorId = ErrorId::None;
        }
    }
    // Power 电平仍在则自动重新使能回 Standby，否则回 Disabled。
    if (powerOn_) {
        if (backend_) backend_->Enable(id_, powerEnPos_, powerEnNeg_);
        state_ = AxisState::Standby;
    } else {
        state_ = AxisState::Disabled;
    }
    instantDone_.push_back(ticket);
    return ticket;
}

void AxisSupervisor::ReleaseStop() {
    stopLocked_ = false;
    const bool stillBraking =
        (state_ == AxisState::Stopping) &&
        ((stopTicket_ >= 0 && !prof_.Done(age_)) || std::fabs(vel_) > kEps);
    if (stillBraking) return;  // 尚未刹停：保持 Stopping，由 Update 刹停到位后转 Standby
    stopTicket_ = -1;
    if (state_ == AxisState::Stopping) state_ = AxisState::Standby;
}

void AxisSupervisor::ReleaseCommand(int ticket) {
    auto it = ledger_.find(ticket);
    if (it == ledger_.end()) return;
    CmdRec& r = it->second;
    if (!r.busy && !r.active) ledger_.erase(it);
}

void AxisSupervisor::NotifyHomingComplete(bool success, ErrorId e) {
    if (state_ != AxisState::Homing || homeTicket_ < 0) return;
    homingWaitBackend_ = false;
    int ticket = homeTicket_;
    homeTicket_ = -1;
    CmdRec* r = FindRec(ticket);
    if (!success) {
        EnterError(e != ErrorId::None ? e : ErrorId::DriveFault);
        return;
    }
    pos_ = homePosition_;   // 回零完成坐标
    vel_ = 0.0;
    state_ = AxisState::Standby;
    if (r) { r->busy = false; r->active = false; r->donePulse = true; }
}

void AxisSupervisor::SetExternalFeedback(double posUnits, double velUnits) {
    extFeedback_ = true;
    extPos_ = posUnits;
    extVel_ = velUnits;
}

// ---- 触摸探针 --------------------------------------------------------------

int AxisSupervisor::ArmProbe(bool risingEdge, bool onlyMeasure, ErrorId& err) {
    if (state_ == AxisState::ErrorDisabled) { err = ErrorId::AxisErrorActive; return -1; }
    if (state_ == AxisState::Disabled) { err = ErrorId::AxisDisabled; return -1; }
    if (stopLocked_) { err = ErrorId::AxisLocked; return -1; }
    // 重复布防：旧票据按中止收口（同一触发输入重新选沿）。
    if (probeArmed_ && probeTicket_ >= 0)
        AbortTicket(probeTicket_, ErrorId::None);

    int ticket = NewTicket();
    CmdRec& r = Rec(ticket);
    r.busy = true;
    r.active = true;   // active 即 FB InOperation
    probeTicket_ = ticket;
    probeArmed_ = true;
    probeOnlyMeasure_ = onlyMeasure;
    probeWaitBackend_ = false;
    if (backend_) {
        BackendResult br = backend_->ProbeArm(id_, risingEdge, onlyMeasure);
        if (!br.ok()) {
            probeArmed_ = false;
            probeTicket_ = -1;
            r.busy = r.active = false;
            err = br.error;
            EnterError(br.error);
            return -1;
        }
        probeWaitBackend_ = true;   // 触发由 Update 内 ProbePoll 采样
    }
    return ticket;
}

int AxisSupervisor::AbortProbe(ErrorId& err) {
    (void)err;
    if (backend_ && probeArmed_) backend_->ProbeAbort(id_);
    if (probeArmed_ && probeTicket_ >= 0)
        AbortTicket(probeTicket_, ErrorId::None);
    probeArmed_ = false;
    probeWaitBackend_ = false;
    probeTicket_ = -1;
    // MC_AbortTrigger 自身的票据：登记即 Done（撤防是电平确认动作）。
    int ticket = NewTicket();
    Rec(ticket).busy = true;
    instantDone_.push_back(ticket);
    return ticket;
}

void AxisSupervisor::NotifyProbeTriggered(double positionUnits) {
    // 后端模式的触发由 ProbePoll 采样；注入只服务无后端仿真。
    if (probeArmed_ && !probeWaitBackend_)
        FinalizeProbe(positionUnits);
}

// ---- SDO 参数读写 ----------------------------------------------------------

int AxisSupervisor::SubmitSdoRead(std::uint32_t parameter, bool asBool,
                                  ErrorId& err) {
    if (state_ == AxisState::ErrorDisabled) { err = ErrorId::AxisErrorActive; return -1; }
    if (state_ == AxisState::Disabled) { err = ErrorId::AxisDisabled; return -1; }
    SdoPacking pk;
    if (!DecodeSdoParameter(parameter, pk) ||
        (asBool && pk.sizeBytes != 1)) {
        err = ErrorId::InvalidParameter;
        return -1;
    }
    const int ticket = NewTicket();
    CmdRec& r = Rec(ticket);
    std::int64_t v = 0;
    if (backend_) {
        BackendResult br = backend_->SdoRead(id_, parameter, pk.sizeBytes, v);
        if (!br.ok()) {
            r.error = true;
            r.errorId = br.error;
            r.donePulse = true;   // 以"完成带错"收口，FB 当拍可见 Error/ErrorID
            return ticket;
        }
    }   // 无后端 fake：读值恒 0（写后读回由后端桩的存储模拟）
    r.sdoInt = v;
    r.sdoReal = static_cast<double>(v);
    r.donePulse = true;           // 同步访问：登记即 Done
    return ticket;
}

int AxisSupervisor::SubmitSdoWrite(std::uint32_t parameter, double value,
                                   bool asBool, ErrorId& err) {
    if (state_ == AxisState::ErrorDisabled) { err = ErrorId::AxisErrorActive; return -1; }
    if (state_ == AxisState::Disabled) { err = ErrorId::AxisDisabled; return -1; }
    SdoPacking pk;
    if (!DecodeSdoParameter(parameter, pk) ||
        (asBool && pk.sizeBytes != 1) || !std::isfinite(value)) {
        err = ErrorId::InvalidParameter;
        return -1;
    }
    const int ticket = NewTicket();
    CmdRec& r = Rec(ticket);
    const std::int64_t iv = asBool ? (value != 0.0 ? 1 : 0)
                                   : static_cast<std::int64_t>(value);  // LREAL→整型截断
    if (backend_) {
        BackendResult br = backend_->SdoWrite(id_, parameter, pk.sizeBytes, iv);
        if (!br.ok()) {
            r.error = true;
            r.errorId = br.error;
        }
    }   // 无后端 fake：丢弃写（无存储语义；写后读回用后端桩）
    r.donePulse = true;           // 同步访问：登记即 Done（错误时 Done+Error 同拍）
    return ticket;
}

int AxisSupervisor::SubmitSdoReadAsync(std::uint32_t parameter, bool asBool,
                                       ErrorId& err) {
    if (state_ == AxisState::ErrorDisabled) { err = ErrorId::AxisErrorActive; return -1; }
    if (state_ == AxisState::Disabled) { err = ErrorId::AxisDisabled; return -1; }
    SdoPacking pk;
    if (!DecodeSdoParameter(parameter, pk) || (asBool && pk.sizeBytes != 1)) {
        err = ErrorId::InvalidParameter;
        return -1;
    }
    const int ticket = NewTicket();
    CmdRec& r = Rec(ticket);
    r.busy = true;
    r.donePulse = false;
    return ticket;
}

int AxisSupervisor::SubmitSdoWriteAsync(std::uint32_t parameter, double value,
                                        bool asBool, ErrorId& err,
                                        std::int64_t* outRawValue) {
    if (state_ == AxisState::ErrorDisabled) { err = ErrorId::AxisErrorActive; return -1; }
    if (state_ == AxisState::Disabled) { err = ErrorId::AxisDisabled; return -1; }
    SdoPacking pk;
    if (!DecodeSdoParameter(parameter, pk) ||
        (asBool && pk.sizeBytes != 1) || !std::isfinite(value)) {
        err = ErrorId::InvalidParameter;
        return -1;
    }
    if (outRawValue != nullptr) {
        *outRawValue = asBool ? (value != 0.0 ? 1 : 0)
                              : static_cast<std::int64_t>(value);
    }
    const int ticket = NewTicket();
    CmdRec& r = Rec(ticket);
    r.busy = true;
    r.donePulse = false;
    return ticket;
}

void AxisSupervisor::CompleteSdoTicket(int ticket, bool ok, ErrorId err,
                                       std::int64_t value) {
    CmdRec* r = FindRec(ticket);
    if (!r) return;
    r->busy = false;
    if (!ok) {
        r->error = true;
        r->errorId = err != ErrorId::None ? err : ErrorId::SdoFailed;
    } else {
        r->sdoInt = value;
        r->sdoReal = static_cast<double>(value);
    }
    r->donePulse = true;
}

void AxisSupervisor::FinalizeProbe(double posUnits) {
    if (!probeArmed_) return;
    probePos_ = posUnits;
    const int ticket = probeTicket_;
    probeArmed_ = false;
    probeWaitBackend_ = false;
    probeTicket_ = -1;
    if (CmdRec* r = FindRec(ticket)) {
        r->busy = false;
        r->active = false;
        r->donePulse = true;   // Done 仅一次
    }
    // onlyMeasure=FALSE：触发即中止在动运动并制动到停（PLCopen 语义），不锁定。
    if (!probeOnlyMeasure_) {
        const bool moving = state_ == AxisState::DiscreteMotion ||
                            state_ == AxisState::ContinuousMotion;
        AbortActive();
        if (moving && std::fabs(vel_) > kEps) {
            StartBraking(-1, /*isStop=*/false, std::max(profD_, 1.0));
        } else if (state_ != AxisState::Stopping) {
            state_ = AxisState::Standby;
        }
    }
}

// ---- 周期推进 --------------------------------------------------------------

void AxisSupervisor::Update(double dt) {
    if (BadFinite(dt) || dt < 0.0) dt = 0.0;

    // 无后端回零：登记后首个周期立即完成。
    if (state_ == AxisState::Homing && homeTicket_ >= 0 && !homingWaitBackend_) {
        NotifyHomingComplete(true);
    }

    // 后端探针轮询：硬件触发沿锁存（0x60BA counts → 工程单位）。
    if (probeArmed_ && probeWaitBackend_ && backend_) {
        bool triggered = false;
        std::int64_t latchCounts = 0;
        BackendResult br = backend_->ProbePoll(id_, triggered, latchCounts);
        if (!br.ok()) {
            const int ticket = probeTicket_;
            probeArmed_ = false;
            probeWaitBackend_ = false;
            probeTicket_ = -1;
            if (CmdRec* r = FindRec(ticket)) {
                r->busy = r->active = false;
                r->error = true;
                r->errorId = br.error;
            }
            EnterError(br.error);
        } else if (triggered) {
            FinalizeProbe(CountsToUnits(latchCounts, config_.scale));
        }
    }

    // Jog 电平：与在动命令的关系为抢占（Aborting 语义，Jog 自身无票据输出）。
    if (powerOn_ && state_ != AxisState::ErrorDisabled &&
        state_ != AxisState::Homing) {
        if (jogWanted_ && !stopLocked_) {
            if ((jogFwd_ && !powerEnPos_) || (!jogFwd_ && !powerEnNeg_)) {
                EnterError(ErrorId::DirectionConflict);
                jogWanted_ = false;
            } else if (!jogActive_ || state_ == AxisState::Standby ||
                       (activeTicket_ >= 0 && activeFinite_)) {
                if (activeTicket_ >= 0) AbortActive();
                jogActive_ = true;
                const double vc = (jogFwd_ ? 1.0 : -1.0) * jogVel_;
                prof_.StartCruise(pos_, vel_, vc, jogA_);
                age_ = 0.0;
                profVmax_ = jogVel_;
                profA_ = profD_ = jogA_;
                activeFinite_ = false;
                state_ = AxisState::ContinuousMotion;
                if (backend_) {
                    VelocityMoveReq v;
                    v.axis = id_;
                    auto cv = VelocityToCounts(vc, config_.scale);
                    auto a = AccelToCounts(jogA_, config_.scale);
                    auto d = AccelToCounts(jogD_, config_.scale);
                    if (cv.ok && a.ok && d.ok) {
                        v.velocityCountsPerSec = cv.value;
                        v.accelCountsPerSec2 = a.value;
                        v.decelCountsPerSec2 = d.value;
                        backend_->VelMove(v);
                    }
                }
            }
        } else if (jogActive_ && !jogWanted_) {
            // 电平撤销：减速到 0（不锁定，停后 Standby）。
            if (state_ == AxisState::ContinuousMotion) {
                prof_.Start(pos_, vel_,
                            (vel_ >= 0 ? 1.0 : -1.0) * vel_ * vel_ /
                                (2.0 * std::max(jogD_, kEps)),
                            std::max(std::fabs(vel_), jogD_), jogD_, jogD_);
                age_ = 0.0;
                activeFinite_ = true;
                state_ = AxisState::Stopping;
                if (backend_) backend_->HaltRaw(id_);
            } else if (state_ == AxisState::Stopping) {
                // 制动中，保持；到位在下面统一收口。
            }
        }
    }

    // 轨迹推进（离散/连续/停止/Jog 制动共用）。
    bool profileLive = state_ == AxisState::DiscreteMotion ||
                       state_ == AxisState::ContinuousMotion ||
                       state_ == AxisState::Stopping;
    if (profileLive) {
        age_ += dt;
        pos_ = prof_.Pos(age_);
        vel_ = prof_.Vel(age_);

        // 运动中若运行方向许可被撤销（MC_Power EnablePositive/EnableNegative 置 FALSE），立即报错停机
        if ((state_ == AxisState::DiscreteMotion || state_ == AxisState::ContinuousMotion) &&
            !DirectionAllowed(vel_)) {
            EnterError(ErrorId::DirectionConflict);
            profileLive = false;
        }
    }
    if (profileLive) {

        // 叠加层独立计时。
        if (superRunning_) {
            superAge_ += dt;
            if (super_.Done(superAge_)) {
                superRunning_ = false;
                if (CmdRec* s = FindRec(superTicket_)) {
                    s->active = false;
                    s->busy = false;
                    s->donePulse = true;
                }
                superTicket_ = -1;
            }
        }

        if (prof_.Finite() && prof_.Done(age_)) {
            pos_ = prof_.EndPosition();
            vel_ = 0.0;
            if (stopTicket_ >= 0) {
                // MC_Stop：到位发 Done；轴保持 Stopping + 锁定直到 Execute 下降沿。
                if (CmdRec* s = FindRec(stopTicket_)) {
                    s->busy = false;
                    s->donePulse = true;
                }
                activeTicket_ = -1;
                activeFinite_ = false;
                state_ = AxisState::Stopping;
                if (!stopLocked_) {   // 理论上 Stop 必锁；防御性解锁
                    stopTicket_ = -1;
                    state_ = AxisState::Standby;
                }
            } else if (haltTicket_ >= 0) {
                if (CmdRec* s = FindRec(haltTicket_)) {
                    s->busy = false;
                    s->donePulse = true;
                }
                haltTicket_ = -1;
                activeTicket_ = -1;
                activeFinite_ = false;
                state_ = AxisState::Standby;
            } else if (jogActive_) {
                jogActive_ = false;
                activeTicket_ = -1;
                state_ = AxisState::Standby;
            } else if (activeTicket_ >= 0) {
                int ticket = activeTicket_;
                if (CmdRec* s = FindRec(ticket)) {
                    s->busy = false;
                    s->active = false;
                    s->inVelocity = false;
                    s->donePulse = true;
                }
                activeTicket_ = -1;
                activeFinite_ = false;
                if (!queue_.empty()) {
                    QueuedCmd q = queue_.front();
                    queue_.pop_front();
                    StartQueued(q);
                } else {
                    state_ = AxisState::Standby;
                }
            } else {
                // 无主有限剖面到位：探针 !onlyMeasure 触发后的制动（票据已收口）。
                activeFinite_ = false;
                state_ = AxisState::Standby;
            }
        } else if (activeTicket_ >= 0 && state_ == AxisState::ContinuousMotion) {
            // 巡航到达：MoveVelocity 的 InVelocity 电平。
            if (CmdRec* s = FindRec(activeTicket_))
                s->inVelocity = !prof_.IsAccelerating(age_);
        }
    }

    // 可选跟随误差监控：仅在配置了阈值（>0）且存在外部反馈、处于使能非回零态时检查
    if (extFeedback_ && config_.maxFollowingError > 0.0 && Enabled() &&
        state_ != AxisState::Homing) {
        if (std::fabs(pos_ - extPos_) > config_.maxFollowingError) {
            EnterError(ErrorId::FollowingError);
        }
    }

    // 即时完成命令（SetPosition/Reset）在周期推进点发 Done 事件。
    for (int ticket : instantDone_) {
        if (CmdRec* s = FindRec(ticket)) {
            s->busy = false;
            s->donePulse = true;
        }
    }
    instantDone_.clear();
}

// ---- 查询 ------------------------------------------------------------------

unsigned AxisSupervisor::StatusWord() const {
    unsigned w = 0;
    if (state_ == AxisState::ErrorDisabled) w |= kStatError;
    if (state_ == AxisState::Disabled) w |= kStatDisabled;
    if (state_ == AxisState::Stopping) w |= kStatStopping;
    if (state_ == AxisState::Homing) w |= kStatHoming;
    if (state_ == AxisState::Standby) w |= kStatStandStill;
    if (state_ == AxisState::DiscreteMotion) w |= kStatDiscreteMotion;
    if (state_ == AxisState::ContinuousMotion) w |= kStatContinuousMotion;
    if (state_ == AxisState::SynchronizedMotion) w |= kStatSynchronizedMotion;
    if (state_ == AxisState::DiscreteMotion ||
        state_ == AxisState::ContinuousMotion ||
        state_ == AxisState::Stopping) {
        if (prof_.IsAccelerating(age_)) w |= kStatAccelerating;
        if (prof_.IsDecelerating(age_)) w |= kStatDecelerating;
        if (state_ == AxisState::ContinuousMotion &&
            !prof_.IsAccelerating(age_) && !prof_.IsDecelerating(age_) &&
            std::fabs(vel_) > kEps) {
            w |= kStatConstantVelocity;
        }
    }
    return w;
}

CommandStatus AxisSupervisor::PollCommand(int ticket) {
    CommandStatus out;
    CmdRec* r = FindRec(ticket);
    if (!r) return out;
    out.busy = r->busy;
    out.active = r->active;
    out.inVelocity = r->inVelocity;
    out.error = r->error;
    out.errorId = r->errorId;
    out.donePulse = r->donePulse;
    out.abortedPulse = r->abortedPulse;
    r->donePulse = false;   // 事件脉冲读后即清
    r->abortedPulse = false;
    return out;
}

int AxisSupervisor::NewTicket() {
    // 票据编码在 TicketSelector 中占 11 位（1..2047，保留 0 为无效），必须环形分配并避开在用票据
    for (int attempt = 0; attempt < 2047; ++attempt) {
        nextTicket_ = (nextTicket_ % 2047) + 1;
        CmdRec* old = FindRec(nextTicket_);
        if (old == nullptr || (!old->busy && !old->active)) {
            return nextTicket_;
        }
    }
    nextTicket_ = (nextTicket_ % 2047) + 1;
    return nextTicket_;
}

int AxisSupervisor::TicketSelector(int ticket, TicketField field) {
    return kTicketSelBase | ((ticket & 0x7FF) << 3) | (field & 0x7);
}

bool AxisSupervisor::DecodeTicketSelector(int selector, int& ticket,
                                          TicketField& field) {
    if ((selector & kTicketSelBase) == 0) return false;
    ticket = (selector >> 3) & 0x7FF;
    field = static_cast<TicketField>(selector & 0x7);
    return true;
}

std::int64_t AxisSupervisor::GetI(int selector) {
    // SDO 立即数据区（0x8000）：不消费脉冲，只读票据挂载值。
    if ((selector & kSdoSelBase) != 0) {
        const int ticket = (selector >> 3) & 0x7FF;
        CmdRec* r = FindRec(ticket);
        return (r && (selector & 7) == kSdoTfInt) ? r->sdoInt : 0;
    }
    int ticket = 0;
    TicketField field = kTfBusy;
    if (DecodeTicketSelector(selector, ticket, field)) {
        // 经 PollCommand 取脉冲（读后清）；电平位不受影响。
        CommandStatus s = PollCommand(ticket);
        switch (field) {
            case kTfBusy: return s.busy ? 1 : 0;
            case kTfActive: return s.active ? 1 : 0;
            case kTfDone: return s.donePulse ? 1 : 0;
            case kTfAborted: return s.abortedPulse ? 1 : 0;
            case kTfError: return s.error ? 1 : 0;
            case kTfInVelocity: return s.inVelocity ? 1 : 0;
            case kTfErrorId: return ErrorCode(s.errorId);
            case kTfPacked: {
                long long w = 0;
                if (s.busy) w |= 1;
                if (s.active) w |= 2;
                if (s.donePulse) w |= 4;
                if (s.abortedPulse) w |= 8;
                if (s.error) w |= 16;
                if (s.inVelocity) w |= 32;
                return w;
            }
        }
        return 0;
    }
    switch (selector) {
        case kSelState: return static_cast<std::int64_t>(state_);
        case kSelStatusWord: return StatusWord();
        case kSelErrorId: return ErrorCode(axisError_);
        case kSelEnabled: return Enabled() ? 1 : 0;
        case kSelInVelocity:
            return (state_ == AxisState::ContinuousMotion &&
                    !prof_.IsAccelerating(age_)) ? 1 : 0;
        default: return 0;
    }
}

double AxisSupervisor::GetR(int selector) const {
    // SDO 立即数据区（0x8000）field0：票据挂载的 LREAL 读值。
    if ((selector & kSdoSelBase) != 0) {
        const int ticket = (selector >> 3) & 0x7FF;
        auto it = ledger_.find(ticket);
        if (it != ledger_.end() && (selector & 7) == kSdoTfReal)
            return it->second.sdoReal;
        return 0.0;
    }
    switch (selector) {
        case kSelRPosition: return extFeedback_ ? extPos_ : pos_;
        case kSelRVelocity: return extFeedback_ ? extVel_ : vel_;
        case kSelRProbePos: return probePos_;
        default: return 0.0;
    }
}

}  // namespace motion
}  // namespace ladderapp
