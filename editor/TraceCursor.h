#pragma once
// Measurement helpers behind the Trace chart's two cursors.
//
// Zero Qt on purpose: what a cursor reports (dt, per-channel delta) is data arithmetic,
// not painting. Keeping it here means the chart, the readout table and the checks all
// use one implementation, and the checks can run without a window.

#include <vector>

namespace ladderapp {
namespace editor {

// Interval statistics over the samples between the cursors (inclusive, order of A/B
// irrelevant): NaN gaps are skipped. valid=false = that channel has no readable sample
// in the interval, which is different from "min == max == avg == 0".
struct TraceStat {
    bool valid = false;
    double min = 0.0;
    double max = 0.0;
    double avg = 0.0;
};

struct TraceMeasure {
    bool valid = false;
    long long aUs = 0;                 // timestamp of cursor A (microseconds of uptime)
    long long bUs = 0;
    long long deltaUs = 0;             // signed: B - A
    std::vector<double> aValues;       // one entry per channel, in column order
    std::vector<double> bValues;
    std::vector<double> deltaValues;   // B - A; NaN when either side is unreadable
    std::vector<TraceStat> stats;      // interval [min(A,B), max(A,B)], per channel
    std::vector<double> slopes;        // (B-A) per second; NaN when dt == 0 or unreadable
};

// Index of the sample closest to tUs. Ties pick the earlier sample (it is the one that
// actually existed before the requested instant). Returns -1 when there are no samples.
int NearestTraceSample(const std::vector<long long>& timesUs, long long tUs);

// Values and dt at two sample indices. valid=false when either index is outside the
// sample range or there are no timestamps, so a caller can show a dash instead of a
// misleading zero.
TraceMeasure MeasureTraceCursors(const std::vector<long long>& timesUs,
                                 const std::vector<std::vector<double>>& cols,
                                 int a, int b);

}  // namespace editor
}  // namespace ladderapp
