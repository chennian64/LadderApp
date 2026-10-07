#pragma once
// 交叉引用表的面板（CODESYS 的 Find References / 引用浏览器）：左边过滤，
// 中间一张引用清单，双击跳过去。
//
// 索引本身在 CrossRefIndex.h（纯数据层，控制台测试直接跑），这里只负责展示与跳转
// 请求。定位能力按语言分两档：ST/IL 有行列可跳，LD/FBD/SFC 只到梯级/节点/转换
//（line = -1，双击只开对应 POU 页签），面板把这件事写在每行的 tooltip 里，
// 不让用户以为"跳不动是 bug"。
#include <QVector>
#include <QWidget>

#include "CrossRefIndex.h"

class QLabel;
class QLineEdit;
class QTableWidget;

namespace ladderapp {
struct ProjectDoc;
}
class VarScope;

class CrossRefPane : public QWidget
{
    Q_OBJECT
public:
    explicit CrossRefPane(QWidget* parent = nullptr);

    // 全工程重建索引并回填表格。调用方须先 syncEditorsToDoc()，否则表里是上一次
    // 同步的内容（页签里刚敲的那几行看不见）。
    void Rebuild(const ladderapp::ProjectDoc& doc, const VarScope& scope);
    // 只看某个变量（设备树/变量表右键"查找引用"进来的路径）；空串 = 全部
    void FocusVariable(const QString& name);

signals:
    // line <= 0 = 图形语言的引用，不能拿去 GotoLine。
    // element = 图形语言的定位串：LD 是 "梯级号" 或 "梯级号/容器下标链"（1 基梯级），
    // 其它语言为空（FBD/SFC 靠 line 之外的其它字段，暂不从这里跳）。
    void jumpRequested(const QString& pou, int line, const QString& element);

private:
    void fillTable();

    QLineEdit* m_filter{nullptr};
    QTableWidget* m_table{nullptr};
    QLabel* m_summary{nullptr};
    QVector<CrossRefHit> m_hits;
};
