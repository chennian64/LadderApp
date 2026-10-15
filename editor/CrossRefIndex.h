#pragma once
// 交叉引用索引（纯数据层，可在控制台测试里直接跑）：给一份工程文档 + 符号表，
// 产出"每个变量被谁、在哪一处引用"。
//
// 定位能力按语言分两档，且**如实标出来**：
//   - ST / IL：源码有文档行，给 行:列（1 基，可直接喂 GotoLine）；
//   - LD / FBD / SFC / CFC：图形语言没有"行"这个概念，只定位到"梯级 N · 元件 M"/
//     "节点 n7"/"转换 t2 条件"/"元件 12"，line = -1。宁可定位粗，也不假装能跳。
//
// 标识符走查与跳过规则复用 VarScope 那一份（注释/字符串/%地址/.成员/声明段/调用名
// 都放过），两边不会漂出两套判据；UI 在 CrossRef.h 的 CrossRefPane。
//
// 归属判据（与 IEC 作用域一致）：一次引用先按**所在 POU 的局部声明**认领，局部没有
// 这个名字才归给全局 —— 同名时局部遮蔽全局，表里不会把两个变量混成一条。
//
// 已知不计入（与判据同源，不是遗漏）：结构体/实例成员访问（Inst.Q 只算引用了
// Inst，成员名被 VarScope 当成员放过）；梯形图里非裸标识符的表达式操作数按标识符
// 逐个收，%地址不算引用某个具名变量。
#include <QString>
#include <QVector>

namespace ladderapp {
struct ProjectDoc;
}
class VarScope;

struct CrossRefHit {
    QString var;         // 被引用的变量名（声明处的拼写）
    QString varType;
    QString declaredBy;  // 声明归属："全局" 或 POU 名
    QString pou;         // 引用所在 POU
    QString lang;        // ST / IL / LD / FBD / SFC / CFC
    QString where;       // 图形语言的人类可读定位（文本语言为空，看 line/col）
    int line = -1;       // 1 基文档行；-1 = 该语言无行概念（不可跳转）
    int col = -1;        // 1 基列
    QString excerpt;     // 行摘录（文本语言）或操作数原文（图形语言）
    // LD 专有的机器定位：rung（0 基，与 Circuit 的 rung 下标一致）+ ldPath
    //（容器下标链，见 Circuit::SelectElementByPath；"" = 该梯级第一个元件）。
    // where 是给人看的文本（"梯级 3 · 元件 2"），这两个是给跳转用的 —— 图形
    // 语言没有行号可跳，只切页签等于没定位。
    int rung = -1;
    QString ldPath;
};

// doc 必须是已同步过编辑器内容的（调用方先 syncEditorsToDoc）；
// scope 提供"哪些名字是已声明变量"（EditorWindow::m_scope 那一份）。
QVector<CrossRefHit> BuildCrossIndex(const ladderapp::ProjectDoc& doc,
                                     const VarScope& scope);
