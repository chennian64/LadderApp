#ifndef CFCDIFF_H
#define CFCDIFF_H

#include <QString>
#include <QStringList>

#include <string>
#include <vector>

#include "DiffCore.h"
#include "ladderapp/iec/CfcModel.hpp"

// CFC adapter for the diff view.
//
// 身份是**元件**（签名进块名/实例/文本/修饰，画布坐标不进），连线单独算一条键
// （"源引脚 > 目标引脚"）。页是一等 item 但它是容器、不产语句，所以不进键表 ——
// 归并时整批保留左侧的页。
//
// 回写与比较共用 GraphEntries 这一条走法（对侧 CFCEmbeddedDiffViewer.Finish 是
// Items.Clear() 后把虚拟左逐条加回去，没有按格补丁）：分成两个函数各走一遍，
// 行号就会对不上，"接受这一格"会写到别的元件上。

namespace cfcdiff {

// 键序里每一格的归属：'E' = items 里第 index 个元件（页除外），
// 'C' = connections 里第 index 条连线。
struct Entry {
    char kind = 'E';
    int index = -1;
    std::string key;
    QString label;
};

std::vector<Entry> GraphEntries(const ladderapp::CfcGraph &g);

// 回写：按 diffcore::VirtualLeft 的格表整图重建左图。
//   * 页不参与对照，整批从左侧保留、置于表头（页不产语句，元素之间的发射序
//     只由非页元件的相对次序决定，所以这样放不改变语义）；
//   * 连线几何另在一张表（按连线 id 查）：只留下还活着的连线那几条，被采纳掉
//     的连线不能留一份没人认领的折线；
//   * 发号器取两侧较大值：采纳过来的元件带着右方的 id，只留左边的水位会造出
//     重复 id。
ladderapp::CfcGraph MergeGraph(const ladderapp::CfcGraph &left,
                               const ladderapp::CfcGraph &right,
                               const std::vector<diffcore::VirtualSlot> &pick);

}  // namespace cfcdiff

#endif // CFCDIFF_H
