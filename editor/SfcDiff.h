#ifndef SFCDIFF_H
#define SFCDIFF_H

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>

#include <string>
#include <vector>

#include "DiffCore.h"

// SFC adapter for the diff view.
//
// SFC is a graph, so the skeleton linearises it into an ordered element list
// (steps, then transitions, then the action table) and lets diffcore align the
// two key sequences -- the same "elements as an ordered list" reading the
// project-compare engine uses (SFCDiff.CompareSegments compares the element
// collections of a segment and recurses into branches).
//
// Two SFC-specific adaptations, both deliberate:
//   * Step x/y are dropped: the canvas position is layout, not semantics, so
//     moving a step around must not show up as a change. (LD has no such
//     coordinate in its rung JSON, so LdDiff needs no equivalent.)
//   * ignoreComments drops the per-element "Comment" key (steps and
//     transitions both carry one).
//
// The chart JSON is what ladderapp::SfcToJson produces and what
// ProjectDoc::PouDoc::sfc holds, so the adapter works on plain JSON and needs
// no SfcChart instance.

namespace sfcdiff {

// The "steps" / "transitions" arrays (empty array when absent).
QJsonArray StepsOf(const QJsonObject &chart);
QJsonArray TransitionsOf(const QJsonObject &chart);

// One canonical key per element: "S:" step, "T:" transition, "A:" action.
// Steps come first (array order), then transitions, then actions -- the type
// prefix keeps a step and a transition from ever comparing equal.
std::vector<std::string> ChartKeys(const QJsonObject &chart,
                                   bool ignoreComments, bool ignoreWhitespace);

// Keys plus one display label per key, in the same order (the view's list
// panes consume the labels; ChartKeys is this with labels == nullptr).
void ChartKeyLabels(const QJsonObject &chart, bool ignoreComments, bool ignoreWhitespace,
                    std::vector<std::string> *keys, QStringList *labels);

// One-line label for the list panes, e.g. "步 s0 · Start" / "转换 t0".
QString ElementLabel(const QJsonValue &element, const QString &kind, int index);

// Total element count (steps + transitions + actions).
int ElementCount(const QJsonObject &chart);

// Whole-chart summary, e.g. "3 步 · 4 转换 · 1 动作".
QString ChartLabel(const QJsonObject &chart);

}  // namespace sfcdiff

#endif // SFCDIFF_H
