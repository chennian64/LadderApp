#include "TraceCursor.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace ladderapp {
namespace editor {

int NearestTraceSample(const std::vector<long long>& timesUs, long long tUs) {
    if (timesUs.empty()) return -1;
    const auto it = std::lower_bound(timesUs.begin(), timesUs.end(), tUs);
    if (it == timesUs.begin()) return 0;
    if (it == timesUs.end()) return static_cast<int>(timesUs.size()) - 1;
    const int hi = static_cast<int>(it - timesUs.begin());
    const int lo = hi - 1;
    // Ties go to the earlier sample: a cursor sitting exactly between two samples should
    // not jump forward just because of rounding.
    return (tUs - timesUs[lo] <= timesUs[hi] - tUs) ? lo : hi;
}

namespace {

double ValueAt(const std::vector<double>& col, int index) {
    if (index < 0 || index >= static_cast<int>(col.size()))
        return std::numeric_limits<double>::quiet_NaN();
    return col[index];
}

}  // namespace

TraceMeasure MeasureTraceCursors(const std::vector<long long>& timesUs,
                                 const std::vector<std::vector<double>>& cols,
                                 int a, int b) {
    TraceMeasure m;
    const int n = static_cast<int>(timesUs.size());
    if (n == 0 || a < 0 || b < 0 || a >= n || b >= n) return m;

    m.valid = true;
    m.aUs = timesUs[a];
    m.bUs = timesUs[b];
    m.deltaUs = m.bUs - m.aUs;

    m.aValues.reserve(cols.size());
    m.bValues.reserve(cols.size());
    m.deltaValues.reserve(cols.size());
    m.stats.reserve(cols.size());
    m.slopes.reserve(cols.size());
    const int lo = std::min(a, b);
    const int hi = std::max(a, b);
    const double dtSec = m.deltaUs / 1e6;
    for (const auto& col : cols) {
        const double va = ValueAt(col, a);
        const double vb = ValueAt(col, b);
        m.aValues.push_back(va);
        m.bValues.push_back(vb);
        // A gap on either side means the delta is unknown, not that the value did not
        // change. NaN keeps that distinction visible all the way to the table.
        m.deltaValues.push_back((std::isnan(va) || std::isnan(vb))
                                    ? std::numeric_limits<double>::quiet_NaN()
                                    : vb - va);

        TraceStat st;
        double sum = 0.0;
        int count = 0;
        for (int i = lo; i <= hi; ++i) {
            const double v = ValueAt(col, i);
            if (std::isnan(v)) continue;
            if (!st.valid) {
                st.min = st.max = v;
                st.valid = true;
            } else {
                st.min = std::min(st.min, v);
                st.max = std::max(st.max, v);
            }
            sum += v;
            ++count;
        }
        if (st.valid) st.avg = sum / count;
        m.stats.push_back(st);
        // Slope is a rate, not a delta: divide by seconds. dt == 0 (both cursors on the
        // same sample) has no slope, same as a missing endpoint.
        m.slopes.push_back((!std::isnan(va) && !std::isnan(vb) && m.deltaUs != 0)
                               ? (vb - va) / dtSec
                               : std::numeric_limits<double>::quiet_NaN());
    }
    return m;
}

}  // namespace editor
}  // namespace ladderapp
