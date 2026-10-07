#include "DeferredMotionBackend.h"

namespace ladderapp {
namespace rt {

void DeferredMotionBackend::Enqueue(std::function<void()> job) {
    pending_.push_back(std::move(job));
}

BackendResult DeferredMotionBackend::Enable(McAxisId axis, bool p, bool n) {
    if (real_) Enqueue([this, axis, p, n] { real_->Enable(axis, p, n); });
    return {};
}
BackendResult DeferredMotionBackend::Disable(McAxisId axis) {
    if (real_) Enqueue([this, axis] { real_->Disable(axis); });
    return {};
}
BackendResult DeferredMotionBackend::Reset(McAxisId axis) {
    if (real_) Enqueue([this, axis] { real_->Reset(axis); });
    return {};
}
BackendResult DeferredMotionBackend::Stop(McAxisId axis, std::int64_t decel) {
    if (real_) Enqueue([this, axis, decel] { real_->Stop(axis, decel); });
    return {};
}
BackendResult DeferredMotionBackend::HaltRaw(McAxisId axis) {
    if (real_) Enqueue([this, axis] { real_->HaltRaw(axis); });
    return {};
}
BackendResult DeferredMotionBackend::Home(const HomeReq& req) {
    if (real_) Enqueue([this, req] { real_->Home(req); });
    return {};
}
BackendResult DeferredMotionBackend::ProfileMove(const ProfileMoveReq& req) {
    if (real_) Enqueue([this, req] { real_->ProfileMove(req); });
    return {};
}
BackendResult DeferredMotionBackend::VelMove(const VelocityMoveReq& req) {
    if (real_) Enqueue([this, req] { real_->VelMove(req); });
    return {};
}
BackendResult DeferredMotionBackend::SetPosOffset(McAxisId axis,
                                                  std::int64_t offset) {
    if (real_) Enqueue([this, axis, offset] { real_->SetPosOffset(axis, offset); });
    return {};
}
BackendResult DeferredMotionBackend::CspEnable(McAxisId axis, bool enabled) {
    if (real_) Enqueue([this, axis, enabled] { real_->CspEnable(axis, enabled); });
    return {};
}
BackendResult DeferredMotionBackend::CspSetTarget(McAxisId axis,
                                                  std::int32_t target) {
    if (real_) Enqueue([this, axis, target] { real_->CspSetTarget(axis, target); });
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
            real_->ProbeArm(axis, risingEdge, onlyMeasure);
        });
    return {};
}
BackendResult DeferredMotionBackend::ProbeAbort(McAxisId axis) {
    if (real_) Enqueue([this, axis] { real_->ProbeAbort(axis); });
    return {};
}
BackendResult DeferredMotionBackend::ProbePoll(McAxisId axis, bool& triggered,
                                               std::int64_t& latchCounts) {
    triggered = false;
    latchCounts = 0;
    if (!real_) return {motion::ErrorId::BackendUnavailable, 0};
    return real_->ProbePoll(axis, triggered, latchCounts);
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
