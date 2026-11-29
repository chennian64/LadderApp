// DeferredMotionBackend：把"会阻塞调用线程的总线动作"从 irvm 执行临界区
// （varsMtx_ 内，MotionHost.command 回调路径）挪到锁外排空（Task 10 TR-10.3）。
//
// 时序（RuntimeEngine 扫描拍）：
//   锁内：irvm 执行 MC FB 体 → AxisSupervisor 状态机/台账更新 → 动作动词经本类
//         入队，立即按"已受理"应答（与旧 ExecuteActions 对 bridge_.Move 的
//         fire-and-forget 派发同语义；总线拒收无法回灌票据，真机上 Move 仅置
//         PDO 输出结构，拒收极少）。
//   锁外：Drain() 按入队 FIFO 调用真实 EtherCatMotionBackend（bridge 单次往返
//         最坏数百 ms 也不会冻住在线监控快照）→ 采样驱动反馈 → supervisor.Update。
//
// 不入队的两类（保持 motion 层同步契约）：
//   - SdoRead/SdoWrite：SubmitSdo* 当拍就要值/错误收口；fake 下为内存字典访问，
//     不阻塞。真机 ec_SDOread 为单次 SDO 往返，阻塞窗口限于该次传输，后续如需
//     进一步消除再引入字典缓存/异步票据（见 Task 10 评审记录）。
//   - ProbePoll：只在 supervisor.Update（已锁外）内每拍轮询，直通即可。
//
// 线程模型：pending_ 仅扫描线程访问（入队在 varsMtx_ 回调、排空在同一线程锁外），
// 无需加锁；UI/上位机线程不得接触本对象。
#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

#include "ladderapp/motion/IMotionBackend.hpp"

namespace ladderapp {
namespace rt {

using motion::BackendResult;
using motion::HomeReq;
using motion::McAxisId;
using motion::ProfileMoveReq;
using motion::VelocityMoveReq;

class DeferredMotionBackend : public motion::IMotionBackend {
public:
    using ErrorCallback = std::function<void(McAxisId, motion::ErrorId)>;

    struct SdoCompletion {
        McAxisId axis = -1;
        int ticket = -1;
        bool ok = true;
        motion::ErrorId error = motion::ErrorId::None;
        std::int64_t value = 0;
    };

    // real 为 nullptr 时动作只入队丢弃（selftest 不挂后端时不应走到，防御兜底）。
    explicit DeferredMotionBackend(motion::IMotionBackend* real) : real_(real) {}
    ~DeferredMotionBackend() override;

    // 绑定后端执行失败回调（Drain 排空真实后端返回非 ok 时回传给对应轴的 AxisSupervisor::EnterError）。
    void SetErrorCallback(ErrorCallback cb) { errorCb_ = std::move(cb); }

    bool IsUp() const override { return real_ != nullptr && real_->IsUp(); }

    BackendResult Enable(McAxisId axis, bool p, bool n) override;
    BackendResult Disable(McAxisId axis) override;
    BackendResult Reset(McAxisId axis) override;
    BackendResult Stop(McAxisId axis, std::int64_t decel) override;
    BackendResult HaltRaw(McAxisId axis) override;
    BackendResult Home(const HomeReq& req) override;
    BackendResult ProfileMove(const ProfileMoveReq& req) override;
    BackendResult VelMove(const VelocityMoveReq& req) override;
    BackendResult SetPosOffset(McAxisId axis, std::int64_t offset) override;
    BackendResult CspEnable(McAxisId axis, bool enabled) override;
    BackendResult CspSetTarget(McAxisId axis, std::int32_t target) override;

    // SDO 同步接口（保留接口兼容）；生产扫描路径优先走下面的异步队列接口。
    BackendResult SdoRead(McAxisId axis, std::uint32_t parameterNumber,
                          int sizeBytes, std::int64_t& value) override;
    BackendResult SdoWrite(McAxisId axis, std::uint32_t parameterNumber,
                           int sizeBytes, std::int64_t value) override;
    BackendResult ProbeArm(McAxisId axis, bool risingEdge,
                           bool onlyMeasure) override;
    BackendResult ProbeAbort(McAxisId axis) override;
    BackendResult ProbePoll(McAxisId axis, bool& triggered,
                            std::int64_t& latchCounts) override;

    // 异步 SDO 请求入队与完成结果轮询（在后台线程执行真实 SDO 往返，不阻塞扫描周期）。
    void EnqueueSdoRead(McAxisId axis, int ticket, std::uint32_t parameterNumber,
                        int sizeBytes);
    void EnqueueSdoWrite(McAxisId axis, int ticket, std::uint32_t parameterNumber,
                         int sizeBytes, std::int64_t value);
    std::vector<SdoCompletion> TakeSdoCompletions();

    // 锁外排空：FIFO 执行本拍入队的全部总线动作后清空。仅扫描线程调用。
    void Drain();

private:
    struct SdoTask {
        bool isWrite = false;
        McAxisId axis = -1;
        int ticket = -1;
        std::uint32_t parameterNumber = 0;
        int sizeBytes = 0;
        std::int64_t value = 0;
    };

    void Enqueue(std::function<void()> job);
    void ReportIfFailed(McAxisId axis, const BackendResult& r);
    void EnsureSdoThreadLocked();
    void SdoWorkerLoop();

    motion::IMotionBackend* real_;
    ErrorCallback errorCb_;
    std::vector<std::function<void()>> pending_;

    std::mutex sdoMtx_;
    std::condition_variable sdoCv_;
    std::deque<SdoTask> sdoQueue_;
    std::vector<SdoCompletion> sdoDone_;
    std::thread sdoThread_;
    bool sdoStarted_ = false;
    bool sdoStop_ = false;
};

}  // namespace rt
}  // namespace ladderapp
