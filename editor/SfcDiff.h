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

// SFC 的键表是"三张数组串成一条"（steps → transitions → actions），所以回写时
// 光有下标不够：还得知道这一格落在哪张表、在该表第几个。ChartEntries 就是那条
// 键序 + 每格的归属；ChartKeyLabels/ChartKeys 都从它派生，避免出现两份走法。
struct Entry {
    char kind = 'S';   // 'S' 步 / 'T' 转换 / 'A' 动作 / 'F' 运行期标志 / 'C' CalcActiveTransOnly
    int index = -1;    // 在该数组里的下标（图级选项项为 0）
    std::string key;
    QString label;
};
std::vector<Entry> ChartEntries(const QJsonObject &chart,
                                bool ignoreComments, bool ignoreWhitespace);

// 回写：按 diffcore::VirtualLeft 的格表整图重建（对侧 SFCEmbeddedDiffViewer.
// Finish 的形状：先 RemoveSegmentContent(implObj.Root) 清空，再把结果元素灌回
// 去）。归并序列里同一张表的元素保持它们之间的先后次序，图表里其它键原样保留
// 自 left（左右都改过的非元素字段不该被这次回写顺手抹掉）。
// 形参名不叫 slots —— Qt 把它定义成关键字宏，一叫它整个声明就散了。
QJsonObject MergeChart(const QJsonObject &left, const QJsonObject &right,
                       const std::vector<diffcore::VirtualSlot> &pick,
                       bool ignoreComments, bool ignoreWhitespace);

// One-line label for the list panes, e.g. "步 s0 · Start" / "转换 t0".
QString ElementLabel(const QJsonValue &element, const QString &kind, int index);

// Total element count (steps + transitions + actions).
int ElementCount(const QJsonObject &chart);

// Whole-chart summary, e.g. "3 步 · 4 转换 · 1 动作".
QString ChartLabel(const QJsonObject &chart);

}  // namespace sfcdiff

#endif // SFCDIFF_H
