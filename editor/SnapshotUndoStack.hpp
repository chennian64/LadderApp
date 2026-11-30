#pragma once
// 统一快照式撤销/重做栈（收口 U1：FBD / SFC / CFC 三套图形编辑器共用）。
//
// 纯 C++17 头文件模板（零 Qt 依赖），底层使用 std::deque<T> 实现 O(1) 队头淘汰。
// 同时支持两种快照工作流：
//   1. 编辑后记录型（FBD / SFC）：Reset(init) → Record(now) → Undo(out) / Redo(out)；
//      栈内维护 current_，自动去重（now == current_ 不入栈）。
//   2. 编辑前压栈型（CFC）：PushBeforeEdit(before) → 失败时 DiscardLastPush() →
//      UndoWithCurrent(cur, out) / RedoWithCurrent(cur, out)。
#include <cstddef>
#include <deque>
#include <utility>

namespace ladderapp {

inline constexpr std::size_t kDefaultSnapshotUndoSteps = 50;

template <typename T>
class SnapshotUndoStack {
public:
    explicit SnapshotUndoStack(std::size_t maxSteps = kDefaultSnapshotUndoSteps)
        : maxSteps_(maxSteps > 0 ? maxSteps : 1) {}

    bool CanUndo() const { return !undo_.empty(); }
    bool CanRedo() const { return !redo_.empty(); }
    std::size_t UndoCount() const { return undo_.size(); }
    std::size_t RedoCount() const { return redo_.size(); }
    std::size_t MaxSteps() const { return maxSteps_; }

    void Clear() {
        undo_.clear();
        redo_.clear();
        current_ = T{};
    }

    // ---- 模式 1：编辑后记录型（FBD / SFC）----
    void Reset(T initial) {
        undo_.clear();
        redo_.clear();
        current_ = std::move(initial);
    }

    const T& Current() const { return current_; }

    bool Record(T next) {
        if (next == current_) return false;
        undo_.push_back(std::move(current_));
        while (undo_.size() > maxSteps_) undo_.pop_front();
        redo_.clear();
        current_ = std::move(next);
        return true;
    }

    bool Undo(T& out) {
        if (undo_.empty()) return false;
        redo_.push_back(std::move(current_));
        current_ = std::move(undo_.back());
        undo_.pop_back();
        out = current_;
        return true;
    }

    bool Redo(T& out) {
        if (redo_.empty()) return false;
        undo_.push_back(std::move(current_));
        while (undo_.size() > maxSteps_) undo_.pop_front();
        current_ = std::move(redo_.back());
        redo_.pop_back();
        out = current_;
        return true;
    }

    // ---- 模式 2：编辑前压栈型（CFC）----
    void PushBeforeEdit(T before) {
        undo_.push_back(std::move(before));
        while (undo_.size() > maxSteps_) undo_.pop_front();
        redo_.clear();
    }

    void DiscardLastPush() {
        if (!undo_.empty()) undo_.pop_back();
    }

    bool UndoWithCurrent(T current, T& out) {
        if (undo_.empty()) return false;
        redo_.push_back(std::move(current));
        out = std::move(undo_.back());
        undo_.pop_back();
        return true;
    }

    bool RedoWithCurrent(T current, T& out) {
        if (redo_.empty()) return false;
        undo_.push_back(std::move(current));
        while (undo_.size() > maxSteps_) undo_.pop_front();
        out = std::move(redo_.back());
        redo_.pop_back();
        return true;
    }

private:
    std::size_t maxSteps_ = kDefaultSnapshotUndoSteps;
    std::deque<T> undo_;
    std::deque<T> redo_;
    T current_{};
};

} // namespace ladderapp
