#include "DiffCore.h"

#include <algorithm>

namespace diffcore {

Result Compare(const std::vector<std::string> &left,
               const std::vector<std::string> &right,
               bool pairSubstitutions)
{
    const int n = (int)left.size();
    const int m = (int)right.size();

    // Suffix LCS table. LD programs are tens-to-hundreds of rungs, so the
    // quadratic table is cheap and keeps the algorithm obviously correct.
    std::vector<std::vector<int>> lcs(n + 1, std::vector<int>(m + 1, 0));
    for(int i = n - 1; i >= 0; i--)
        for(int j = m - 1; j >= 0; j--)
            lcs[i][j] = (left[i] == right[j])
                            ? lcs[i + 1][j + 1] + 1
                            : std::max(lcs[i + 1][j], lcs[i][j + 1]);

    // Raw edit script: same / delete-left / add-right.
    struct Op {
        bool same;
        int li;   // -1 = not from the left list
        int ri;   // -1 = not from the right list
    };
    std::vector<Op> ops;
    ops.reserve((size_t)(n + m));
    int i = 0, j = 0;
    while(i < n && j < m) {
        if(left[i] == right[j]) {
            ops.push_back(Op{true, i, j});
            i++;
            j++;
        } else if(lcs[i + 1][j] >= lcs[i][j + 1]) {
            ops.push_back(Op{false, i, -1});
            i++;
        } else {
            ops.push_back(Op{false, -1, j});
            j++;
        }
    }
    while(i < n) ops.push_back(Op{false, i++, -1});
    while(j < m) ops.push_back(Op{false, -1, j++});

    Result r;

    // Walk maximal non-same runs; pair deletions with additions into Changed.
    size_t k = 0;
    while(k < ops.size()) {
        if(ops[k].same) {
            r.rows.push_back(Row{StateSame, ops[k].li, ops[k].ri});
            k++;
            continue;
        }
        size_t end = k;
        std::vector<int> dels, adds;
        while(end < ops.size() && !ops[end].same) {
            if(ops[end].li >= 0) dels.push_back(ops[end].li);
            else                 adds.push_back(ops[end].ri);
            end++;
        }
        // A rename must not masquerade as a change: with the pass off the run
        // stays separate Added/Deleted rows (the project compare relies on
        // this, since a POU's name is its identity).
        const size_t pairs = pairSubstitutions ? std::min(dels.size(), adds.size()) : 0;
        for(size_t p = 0; p < pairs; p++)
            r.rows.push_back(Row{StateChanged, dels[p], adds[p]});
        for(size_t p = pairs; p < dels.size(); p++)
            r.rows.push_back(Row{StateDeleted, dels[p], -1});
        for(size_t p = pairs; p < adds.size(); p++)
            r.rows.push_back(Row{StateAdded, -1, adds[p]});
        k = end;
    }

    r.accepts.assign(r.rows.size(), AcceptPending);
    Recount(r);
    return r;
}

void Recount(Result &r)
{
    r.additions = 0;
    r.deletions = 0;
    r.changes = 0;
    for(const Row &row : r.rows) {
        switch(row.state) {
        case StateAdded:   r.additions++; break;
        case StateDeleted: r.deletions++; break;
        case StateChanged: r.changes++;   break;
        default: break;
        }
    }
}

int FirstDiff(const Result &r)
{
    for(size_t i = 0; i < r.rows.size(); i++)
        if(r.rows[i].state != StateSame) return (int)i;
    return -1;
}

int LastDiff(const Result &r)
{
    for(int i = (int)r.rows.size() - 1; i >= 0; i--)
        if(r.rows[i].state != StateSame) return i;
    return -1;
}

int NextDiff(const Result &r, int from)
{
    for(int i = from + 1; i < (int)r.rows.size(); i++)
        if(r.rows[i].state != StateSame) return i;
    return -1;
}

int PrevDiff(const Result &r, int from)
{
    for(int i = from - 1; i >= 0; i--)
        if(r.rows[i].state != StateSame) return i;
    return -1;
}

std::vector<VirtualSlot> VirtualLeft(const Result &r)
{
    const bool hasAccepts = r.accepts.size() == r.rows.size();
    std::vector<VirtualSlot> out;
    out.reserve(r.rows.size());
    for(size_t i = 0; i < r.rows.size(); i++) {
        const Row &row = r.rows[i];
        const bool take = hasAccepts && r.accepts[i] == AcceptAccepted;
        VirtualSlot slot;
        switch(row.state) {
        case StateSame:
            slot.left = row.left;
            break;
        case StateAdded:                     // 只右有
            slot.right = take ? row.right : -1;
            break;
        case StateDeleted:                   // 只左有
            slot.left = take ? -1 : row.left;
            break;
        case StateChanged:
            if(take) slot.right = row.right;
            else     slot.left = row.left;
            break;
        }
        // 一格里两侧都没有（采纳了对方的删除，或本地新增被拒）⇒ 这一格在
        // 结果里不出现 —— 对侧 Finish 也是 null 就直接跳过、不补空 network。
        if(slot.left >= 0 || slot.right >= 0) out.push_back(slot);
    }
    return out;
}

bool IsDirty(const Result &r)
{
    return AcceptedCount(r) > 0;
}

int PendingCount(const Result &r)
{
    int n = 0;
    for(size_t i = 0; i < r.rows.size(); i++)
        if(r.rows[i].state != StateSame &&
           r.accepts.size() == r.rows.size() && r.accepts[i] == AcceptPending) n++;
    return n;
}

int AcceptedCount(const Result &r)
{
    int n = 0;
    if(r.accepts.size() != r.rows.size()) return 0;
    for(size_t i = 0; i < r.rows.size(); i++)
        if(r.rows[i].state != StateSame && r.accepts[i] == AcceptAccepted) n++;
    return n;
}

void SetAllAccepts(Result &r, Accept a)
{
    if(r.accepts.size() != r.rows.size())
        r.accepts.assign(r.rows.size(), AcceptPending);
    for(size_t i = 0; i < r.rows.size(); i++)
        if(r.rows[i].state != StateSame) r.accepts[i] = a;
}

}  // namespace diffcore
