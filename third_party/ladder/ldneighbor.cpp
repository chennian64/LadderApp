#include "ldneighbor.h"

#include <algorithm>
#include <limits>

namespace ldnb {

namespace {

// Inclusive-span intersection: [la,ra] and [lb,rb] share at least one unit.
// CODESYS's own GfxCellBoundsList.GetOverlap assumes pixel rectangles with a
// positive extent, so a 1-cell-wide element would come out as "no overlap"
// here; the inclusive test is the cell-grid equivalent.
bool Overlaps1D(int la, int ra, int lb, int rb)
{
    return std::max(la, lb) <= std::min(ra, rb);
}

// The FindXMostCell family: first item holding the extreme value wins (input
// order), which is what CODESYS's `gfxCell == null || <strict compare>` loop
// does when the set is still unsorted.
int ExtremeIdx(const std::vector<Item> &items, Dir dir)
{
    int best = 0;
    for(size_t k = 1; k < items.size(); k++) {
        switch(dir) {
        case DirDown:  if(items[k].rect.top    < items[best].rect.top)    best = (int)k; break;
        case DirUp:    if(items[k].rect.bottom > items[best].rect.bottom) best = (int)k; break;
        case DirRight: if(items[k].rect.left   < items[best].rect.left)   best = (int)k; break;
        case DirLeft:  if(items[k].rect.right  > items[best].rect.right)  best = (int)k; break;
        }
    }
    return best;
}

}  // namespace

int FindNeighbor(const std::vector<Item> &items, int anchor, Dir dir)
{
    if(items.empty()) return -1;

    // No current element: wrap to the opposite extreme (FindX(null)).
    if(anchor < 0 || anchor >= (int)items.size())
        return items[ExtremeIdx(items, dir)].id;

    const Rect a = items[anchor].rect;
    int bestGap = std::numeric_limits<int>::max();
    int best = -1;

    for(size_t k = 0; k < items.size(); k++) {
        // An element is never its own neighbour. CODESYS gets this for free
        // (a cell has a positive extent, so its own gap is negative); on the
        // cell grid a one-cell element has top == bottom / left == right, so
        // the half-space test alone would let it match itself.
        if((int)k == anchor) continue;

        const Rect &r = items[k].rect;
        int gap = 0;
        bool perpendicular = false;
        switch(dir) {
        case DirDown:
            gap = r.top - a.bottom;
            perpendicular = Overlaps1D(a.left, a.right, r.left, r.right);
            break;
        case DirUp:
            gap = a.top - r.bottom;
            perpendicular = Overlaps1D(a.left, a.right, r.left, r.right);
            break;
        case DirLeft:
            gap = a.left - r.right;
            perpendicular = Overlaps1D(a.top, a.bottom, r.top, r.bottom);
            break;
        case DirRight:
            gap = r.left - a.right;
            perpendicular = Overlaps1D(a.top, a.bottom, r.top, r.bottom);
            break;
        }
        // Strictly in the direction's half-space, and sharing the perpendicular
        // band. The band test is what keeps LD navigation sane: without it a
        // Left from one rung would happily land on an element of another rung
        // (CODESYS only *prefers* overlap; on our denser grid that preference
        // has to be a filter -- see the header note).
        if(gap < 0 || !perpendicular) continue;

        if(gap < bestGap) {   // nearest wins; ties keep the earlier (scan-order) item
            bestGap = gap;
            best = (int)k;
        }
    }

    return (best < 0) ? -1 : items[best].id;
}

std::vector<Links> BuildLinks(const std::vector<Item> &items)
{
    const int n = (int)items.size();
    std::vector<Links> links(n);
    for(int i = 0; i < n; i++) {
        links[i].left  = FindNeighbor(items, i, DirLeft);
        links[i].right = FindNeighbor(items, i, DirRight);
        links[i].up    = FindNeighbor(items, i, DirUp);
        links[i].down  = FindNeighbor(items, i, DirDown);
    }

    auto idxOf = [&](int id) {
        for(int k = 0; k < n; k++)
            if(items[k].id == id) return k;
        return -1;
    };

    // Fill missing reverse links so the chain is mutual (CODESYS's explicit
    // SetMutual*NeighborLinks invariant). Only -1 slots are filled: an
    // existing link is never overwritten, so this cannot contradict the
    // geometry -- it only closes one-way gaps.
    for(int i = 0; i < n; i++) {
        if(links[i].right >= 0) {
            const int j = idxOf(links[i].right);
            if(j >= 0 && links[j].left < 0) links[j].left = items[i].id;
        }
        if(links[i].left >= 0) {
            const int j = idxOf(links[i].left);
            if(j >= 0 && links[j].right < 0) links[j].right = items[i].id;
        }
        if(links[i].down >= 0) {
            const int j = idxOf(links[i].down);
            if(j >= 0 && links[j].up < 0) links[j].up = items[i].id;
        }
        if(links[i].up >= 0) {
            const int j = idxOf(links[i].up);
            if(j >= 0 && links[j].down < 0) links[j].down = items[i].id;
        }
    }

    return links;
}

}  // namespace ldnb
