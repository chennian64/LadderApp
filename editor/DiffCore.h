#ifndef DIFFCORE_H
#define DIFFCORE_H

// Generic side-by-side diff model.
//
// Ported from the project-compare contract the CODESYS NWL/SFC editors consume
// (NWLDiff.cs / NetworkDiff.cs): a diff engine aligns two item sequences and
// reports one DiffState per aligned slot plus one AcceptState per slot, and the
// object-level diff aggregates the counts.
//
//   DiffState -- NWLDiff.Calculate() counts via `diffState - 1` (case 0 ->
//   Added, case 3 -> Changed, case 1 -> Deleted) and GetVirtualLeftNetwork
//   passes state 0 straight through as "unchanged". So: 0 Same / 1 Added /
//   2 Deleted / 4 Changed. We use a dense 0..3 here (the reference's 3 is
//   unused and its 4 is just "Changed").
//
//   AcceptState -- 0 still pending, 1 accepted, 2 rejected (NWLDiff.
//   GetVirtualLeftNetwork: `acceptState == 0` keeps the left/original, `== 1`
//   takes the right/change).
//
// Input is plain std::string keys, so the whole state machine is pinned headless
// by the self-test.

#include <string>
#include <vector>

namespace diffcore {

enum State {
    StateSame = 0,
    StateAdded = 1,
    StateDeleted = 2,
    StateChanged = 3,
};

enum Accept {
    AcceptPending = 0,
    AcceptAccepted = 1,
    AcceptRejected = 2,
};

struct Row {
    State state = StateSame;
    int left = -1;    // index into the left list, -1 = absent on this side
    int right = -1;   // index into the right list, -1 = absent on this side
};

struct Result {
    std::vector<Row> rows;
    std::vector<Accept> accepts;   // one per row, all AcceptPending at first
    int additions = 0;
    int deletions = 0;
    int changes = 0;

    int diffCount() const { return additions + deletions + changes; }
    bool isDiff(int row) const {
        return row >= 0 && row < (int)rows.size() && rows[row].state != StateSame;
    }
};

// LCS alignment of the two key lists, then a substitution pass: a run of
// deletions sitting opposite a run of additions inside the same gap is paired
// up positionally into Changed rows (any remainder stays a pure add/delete).
// That is what yields the four states instead of just add/delete.
//
// `pairSubstitutions` controls that pass. It is on for the sequence adapters
// (LD rungs, SFC elements), where "one item replaced by another" is a change.
// The project compare turns it off: there the POU name is the identity, so a
// rename must read as Deleted + Added, and a same-name row is promoted to
// Changed by the caller after comparing the content.
Result Compare(const std::vector<std::string> &left,
               const std::vector<std::string> &right,
               bool pairSubstitutions = true);

// Recompute the four counters from the current row states. Callers that flip a
// row's state after Compare (the project compare promotes same-name rows to
// Changed) use this instead of tracking the deltas by hand.
void Recount(Result &r);

// Navigation over the rows (CODESYS IEmbeddedDiffViewer's NextDiff/PrevDiff):
// every helper returns a row index, or -1 when there is nothing in that
// direction.
int FirstDiff(const Result &r);
int LastDiff(const Result &r);
int NextDiff(const Result &r, int from);
int PrevDiff(const Result &r, int from);

// ---- 回写（CODESYS NWLEmbeddedDiffViewer.Finish(bCommit) 的那一步）----
//
// 对侧把回写作成"整份左对象重建"：清空左 POU 的 network 表，再把
// NWLDiff.GetVirtualLeftNetwork(j) 逐条 append 回去（NWL 与 CFC/SFC 三个
// 内嵌视图同形）。没有"只补一格"的按格写 —— 一格被接受也照样整表重建，
// 未处理的那几格因为"取左"而自然落回原样。这里同形：算出每一格最终取
// 哪一侧，具体怎么落进文档由各语言的适配器负责。
//
// 每一格的取舍（对侧 switch 的直译，我方 StateAdded/StateDeleted 的命名
// 与对侧相反，见文件头）：
//   StateSame                  -> 左（两侧同内容，取哪边都一样）
//   StateDeleted（只左有）      -> 接受=该格不产出（采纳对方的删除）
//                                 未处理/拒绝=保留左
//   StateAdded  （只右有）      -> 接受=取右（采纳对方的新增）
//                                 未处理/拒绝=该格不产出（左本来没有）
//   StateChanged               -> 接受=取右，否则=取左
//
// 对侧的接受态只有 0/1 两个值真被写过（值 2 一路 Debug.Fail），"拒绝"在
// 对侧是显示模式（CanOpposeChanges）而不是状态；我方把 2 当"明确保留本地"，
// 回写结果与未处理一致，但表格里能看出用户点过。
struct VirtualSlot {
    int left = -1;
    int right = -1;   // 至多一个 >= 0；两个都 -1 = 这一格在结果里不出现
};

std::vector<VirtualSlot> VirtualLeft(const Result &r);

// 对侧 IsDirty 同口径：有任意一格被接受过才需要回写。
bool IsDirty(const Result &r);
int PendingCount(const Result &r);
int AcceptedCount(const Result &r);

// 对侧 SetAllAcceptStates：只作用在差异行，Same 行保持未处理。
void SetAllAccepts(Result &r, Accept a);

}  // namespace diffcore

#endif // DIFFCORE_H
