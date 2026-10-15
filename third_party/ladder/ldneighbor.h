#ifndef LDNEIGHBOR_H
#define LDNEIGHBOR_H

// Element-level 4-neighbour query for the LD canvas.
//
// Ported from the CODESYS NWL control stack: the geometric fallback behind
// GfxEdControl::GetSelectable{Left,Right,Top,Bottom}NeighborCell, i.e.
// InoControls/GfxCellBoundsList.cs (the semantic INeighborCells links the
// NWL layout sets are the other half -- see Circuit::NeighborOf for how this
// build wires the two together).
//
// The rules are pure integer geometry (no Qt types, no state), so they can be
// pinned headless by the self-test:
//
//   * a candidate is never the anchor itself;
//   * it must sit strictly in the direction's half-space
//     (Left:  candidate.right <= anchor.left,  etc.);
//   * it must share the perpendicular band (Left/Right: the vertical spans
//     intersect; Up/Down: the horizontal spans intersect);
//   * among the survivors the SMALLEST gap along the traversal axis wins;
//     ties keep the earlier item, so the result depends only on the input
//     order (the canvas feeds matrix scan order).
//
// Two of those are deliberate adaptations of the CODESYS original, because our
// items live on a cell grid rather than on pixel rectangles:
//
//   * self-exclusion. CODESYS gets it for free (a cell has a positive extent,
//     so its own gap is negative); here a one-cell element has top == bottom
//     and left == right, so the half-space test alone would match itself.
//   * the perpendicular band is a FILTER, not merely a preference. CODESYS
//     ranks by "any overlap beats none" and only then by gap; on the sparser
//     NWL layout that is fine, but on our denser grid it would let a Left from
//     one rung land on an element of a completely different rung.
//
// An out-of-range anchor (no current element) wraps to the opposite extreme --
// Left -> right-most, Right -> left-most, Up -> bottom-most, Down -> top-most
// -- which is CODESYS's FindX(null) path. A valid anchor never wraps: the
// boundary simply has no neighbour, and that is what the "edges are empty"
// self-test asserts.

#include <vector>

#include "export.h"   // LD_EXPORT：本模块编进 ladder.dll，编辑器侧要导入

namespace ldnb {

// Direction codes. The numeric order matches Circuit's NB_* codes.
enum Dir {
    DirLeft  = 0,
    DirUp    = 1,
    DirRight = 2,
    DirDown  = 3,
};

// Inclusive bounds (only ordering and overlap matter, so the open/closed
// choice is irrelevant).
struct Rect {
    int left;
    int top;
    int right;    // inclusive
    int bottom;   // inclusive
};

struct Item {
    Rect rect;
    int  id;      // caller-owned identifier (index into the caller's array)
};

// id of the neighbour of items[anchor] in `dir`, or -1 when there is none
// (empty list, or nothing in that half-space). `anchor` outside [0, size)
// behaves like CODESYS's null cell and wraps to the opposite extreme.
LD_EXPORT int FindNeighbor(const std::vector<Item> &items, int anchor, Dir dir);

// The bidirectional chain: four neighbour ids per item (-1 = none).
struct Links {
    int left;
    int right;
    int up;
    int down;
};

// Builds the chain with FindNeighbor and then fills in any missing reverse
// link (CODESYS sets both ends explicitly at layout time --
// SetMutualHorizontalNeighborLinks / SetMutualVerticalNeighborLinks -- so the
// chain is mutual by construction; the fill-in reproduces that invariant for
// the geometric derivation).
LD_EXPORT std::vector<Links> BuildLinks(const std::vector<Item> &items);

}  // namespace ldnb

#endif // LDNEIGHBOR_H
