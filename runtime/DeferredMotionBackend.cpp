#include "DeferredMotionBackend.h"

namespace ladderapp {
namespace rt {

DeferredMotionBackend::~DeferredMotionBackend() {
    {
        std::lock_guard<std::mutex> lk(sdoMtx_);
        sdoStop_ = true;
    }
    sdoCv_.notify_all();
    if (sdoThread_.joinable()) sdoThread_.join();
}

void DeferredMotionBackend::Enqueue(std::function<void()> job) {
    pending_.push_back(std::move(job));
}

void DeferredMotionBackend::ReportIfFailed(McAxisId axis, const BackendResult& r) {
    if (!r.ok() && errorCb_) errorCb_(axis, r.error);
}

BackendResult DeferredMotionBackend::Enable(McAxisId axis, bool p, bool n) {
    if (real_) Enqueue([this, axis, p, n] { ReportIfFailed(axis, real_->Enable(axis, p, n)); });
    return {};
}
BackendResult DeferredMotionBackend::Disable(McAxisId axis) {
    if (real_) Enqueue([this, axis] { ReportIfFailed(axis, real_->Disable(axis)); });
    return {};
}
BackendResult DeferredMotionBackend::Reset(McAxisId axis) {
    if (real_) Enqueue([this, axis] { ReportIfFailed(axis, real_->Reset(axis)); });
    return {};
}
BackendResult DeferredMotionBackend::Stop(McAxisId axis, std::int64_t decel) {
    if (real_) Enqueue([this, axis, decel] { ReportIfFailed(axis, real_->Stop(axis, decel)); });
    return {};
}
BackendResult DeferredMotionBackend::HaltRaw(McAxisId axis) {
    if (real_) Enqueue([this, axis] { ReportIfFailed(axis, real_->HaltRaw(axis)); });
    return {};
}
BackendResult DeferredMotionBackend::Home(const HomeReq& req) {
    if (real_) Enqueue([this, req] { ReportIfFailed(req.axis, real_->Home(req)); });
    return {};
}
BackendResult DeferredMotionBackend::ProfileMove(const ProfileMoveReq& req) {
    if (real_) Enqueue([this, req] { ReportIfFailed(req.axis, real_->ProfileMove(req)); });
    return {};
}
BackendResult DeferredMotionBackend::VelMove(const VelocityMoveReq& req) {
    if (real_) Enqueue([this, req] { ReportIfFailed(req.axis, real_->VelMove(req)); });
    return {};
}
BackendResult DeferredMotionBackend::SetPosOffset(McAxisId axis,
                                                  std::int64_t offset) {
    if (real_) Enqueue([this, axis, offset] { ReportIfFailed(axis, real_->SetPosOffset(axis, offset)); });
    return {};
}
BackendResult DeferredMotionBackend::CspEnable(McAxisId axis, bool enabled) {
    if (real_) Enqueue([this, axis, enabled] { ReportIfFailed(axis, real_->CspEnable(axis, enabled)); });
    return {};
}
BackendResult DeferredMotionBackend::CspSetTarget(McAxisId axis,
                                                  std::int32_t target) {
    if (real_) Enqueue([this, axis, target] { ReportIfFailed(axis, real_->CspSetTarget(axis, target)); });
    return {};
}

BackendResult DeferredMotionBackend::SdoRead(McAxisId axis,
                                             std::uint32_t parameterNumber,
                                             int sizeBytes,
                                             std::int64_t& value) {
    value = 0;
    if (!real_) return {};  // 无后端仿真：读值恒 0（motion 层无后端时同语义）
    return real_->SdoRead(axis, parameterNumber, sizeBytes, value);
}
BackendResult DeferredMotionBackend::SdoWrite(McAxisId axis,
                                              std::uint32_t parameterNumber,
                                              int sizeBytes,
                                              std::int64_t value) {
    if (!real_) return {};
    return real_->SdoWrite(axis, parameterNumber, sizeBytes, value);
}
BackendResult DeferredMotionBackend::ProbeArm(McAxisId axis, bool risingEdge,
                                              bool onlyMeasure) {
    if (real_)
        Enqueue([this, axis, risingEdge, onlyMeasure] {
            ReportIfFailed(axis, real_->ProbeArm(axis, risingEdge, onlyMeasure));
        });
    return {};
}
BackendResult DeferredMotionBackend::ProbeAbort(McAxisId axis) {
    if (real_) Enqueue([this, axis] { ReportIfFailed(axis, real_->ProbeAbort(axis)); });
    return {};
}
BackendResult DeferredMotionBackend::ProbePoll(McAxisId axis, bool& triggered,
                                               std::int64_t& latchCounts) {
    triggered = false;
    latchCounts = 0;
    if (!real_) return {motion::ErrorId::BackendUnavailable, 0};
    return real_->ProbePoll(axis, triggered, latchCounts);
}

void DeferredMotionBackend::EnsureSdoThreadLocked() {
    if (sdoStarted_) return;
    sdoStarted_ = true;
    sdoThread_ = std::thread(&DeferredMotionBackend::SdoWorkerLoop, this);
}

void DeferredMotionBackend::EnqueueSdoRead(McAxisId axis, int ticket,
                                           std::uint32_t parameterNumber,
                                           int sizeBytes) {
    std::lock_guard<std::mutex> lk(sdoMtx_);
    EnsureSdoThreadLocked();
    sdoQueue_.push_back(SdoTask{false, axis, ticket, parameterNumber, sizeBytes, 0});
    sdoCv_.notify_one();
}

void DeferredMotionBackend::EnqueueSdoWrite(McAxisId axis, int ticket,
                                            std::uint32_t parameterNumber,
                                            int sizeBytes, std::int64_t value) {
    std::lock_guard<std::mutex> lk(sdoMtx_);
    EnsureSdoThreadLocked();
    sdoQueue_.push_back(SdoTask{true, axis, ticket, parameterNumber, sizeBytes, value});
    sdoCv_.notify_one();
}

std::vector<DeferredMotionBackend::SdoCompletion> DeferredMotionBackend::TakeSdoCompletions() {
    std::lock_guard<std::mutex> lk(sdoMtx_);
    std::vector<SdoCompletion> out;
    out.swap(sdoDone_);
    return out;
}

void DeferredMotionBackend::SdoWorkerLoop() {
    for (;;) {
        SdoTask task;
        {
            std::unique_lock<std::mutex> lk(sdoMtx_);
            sdoCv_.wait(lk, [this] { return sdoStop_ || !sdoQueue_.empty(); });
            if (sdoStop_ && sdoQueue_.empty()) return;
            task = sdoQueue_.front();
            sdoQueue_.pop_front();
        }
        SdoCompletion comp;
        comp.axis = task.axis;
        comp.ticket = task.ticket;
        if (!real_) {
            comp.ok = true;
            comp.value = 0;
        } else if (task.isWrite) {
            BackendResult br = real_->SdoWrite(task.axis, task.parameterNumber,
                                               task.sizeBytes, task.value);
            comp.ok = br.ok();
            comp.error = br.error;
        } else {
            std::int64_t val = 0;
            BackendResult br = real_->SdoRead(task.axis, task.parameterNumber,
                                              task.sizeBytes, val);
            comp.ok = br.ok();
            comp.error = br.error;
            comp.value = val;
        }
        {
            std::lock_guard<std::mutex> lk(sdoMtx_);
            sdoDone_.push_back(comp);
        }
    }
}

void DeferredMotionBackend::Drain() {
    if (pending_.empty()) return;
    // 每拍新建：闭包执行期间 supervisor.Update 可能再入队（如 jog 速度下发），
    // 那些动作留给下一拍排空，保证 Drain 自身有界。
    std::vector<std::function<void()>> jobs;
    jobs.swap(pending_);
    for (auto& job : jobs) job();
}

}  // namespace rt
}  // namespace ladderapp
