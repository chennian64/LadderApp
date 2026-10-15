#ifndef LDDIFF_H
#define LDDIFF_H

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>

#include <string>
#include <vector>

#include "DiffCore.h"

// LD adapter for the diff view.
//
// Comparison granularity is the **network (rung)**, mirroring CODESYS
// NWLDiff (SeparateNetworks -> IDiffEngine.Compare); a changed rung is then
// narrowed down to its elements by NetworkDiff. We stop at the rung level for
// this skeleton: each rung becomes one canonical key, and the diff engine
// aligns the two key sequences.
//
// The ladder JSON is what Circuit::SaveProjectToBuffer produces (the "Program"
// array) and what ProjectDoc::PouDoc::ladder holds, so the adapter works on
// plain JSON and needs no Circuit instance.

namespace lddiff {

// The "Program" array of a ladder JSON object (empty array when absent).
QJsonArray ProgramOf(const QJsonObject &ladderJson);

// One canonical key per rung (compact, key-sorted JSON -- QJsonObject
// serialises in key order, so the text is stable across runs).
//   ignoreComments   drops RungComment plus every element-level Comment node
//                    (CODESYS NWLDiff's bIgnoreComments);
//   ignoreWhitespace collapses runs of whitespace inside string values
//                    (NWLDiff's bIgnoreWhitespace).
std::vector<std::string> RungKeys(const QJsonArray &program,
                                  bool ignoreComments, bool ignoreWhitespace);

// One-line rung summary for the list panes, e.g. "3. 4 个元件 · 启动".
QString RungLabel(const QJsonValue &rung, int index);

// 梯级**内**的元素键表（CODESYS NetworkDiff 那一层：把变化了的 network 再往细里对）。
// 梯级级视图里某一行点「详情」就走这里：左右两边各自把这两个梯级的元件逐个对齐，
// 于是"这一梯级变了"能看清是"哪个触点换了名字"。labels 可以为空。
void RungElementKeys(const QJsonValue &rung, bool ignoreComments, bool ignoreWhitespace,
                     std::vector<std::string> *keys, QStringList *labels);

// How many real elements a rung carries (placeholders/comments included, so a
// comment-only edit still moves the count the way the canvas shows it).
int RungElementCount(const QJsonValue &rung);

// 回写：按 diffcore::VirtualLeft 给出的格表，把左右两份 "Program" 数组归并成
// 一份新的（对侧 NWLEmbeddedDiffViewer.Finish 的形状 —— 清空左对象的 network
// 表，再把虚拟左序列逐条 append 回去，没有按格补丁）。
// 越界的下标按"该格不产出"处理：调用方的键表若与这里的表不是同一份，宁可少
// 一条也不要拿坏下标去取 JSON。
// 形参叫 pick 不叫 slots —— Qt 把 slots 定义成关键字宏，一叫它整个声明就散了。
QJsonArray MergeProgram(const QJsonArray &left, const QJsonArray &right,
                        const std::vector<diffcore::VirtualSlot> &pick);

}  // namespace lddiff

#endif // LDDIFF_H
