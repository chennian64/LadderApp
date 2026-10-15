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

}  // namespace diffcore

#endif // DIFFCORE_H
