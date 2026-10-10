#ifndef LDCELL_H
#define LDCELL_H
// ---- LdCell：绘制管线的"几何对象"层（P2，2026-10-08 绘制管线改造）----
// 见 docs/LadderApp绘制管线改造规划-2026-10-08.md。管线拆成两半：
//
//   布局半程（DrawWidget::BuildRungLayout / LayoutWalkElement）：
//     走查梯级、推进游标（与旧 DrawElement/DrawLeafBody 同一批算式），每个叶子
//     产出一个 LdCell —— "元件 + 它落在哪"的纯数据；量宽/量高/列宽表统一由
//     这一次走查承担（G2：同一版面算法四份拷贝只留一份）。
//
//   落笔半程（DrawWidget::PaintRungLayout / PaintCell）：
//     按层遍历 cells，把绘制**委托**给既有绘制函数（DrawLeaf → DrawLeafBody /
//     DrawInsnBox 一路）。落笔期不再算几何。委托口径 = 同一个函数、同一组入参，
//     与旧路径像素一致（这是本步能"零回归"的底气所在）。
//
// 过渡期混合模式：整级判定 —— 梯级里出现并联子电路或未迁移叶时整级回退旧路径
// （级内不混用，避免落笔次序漂移）。LD_LAYOUT=0 可强制全旧路径（新旧对拍用）。
//
// 刻意简化（不照抄 CODESYS）：不做树形容器、不做 Id→Cell 哈希表；每梯级一条
// flat 列表，模型指针（ElemLeaf*）天然就是键。
#include "ldmicro.h"
#include <QtCore/qglobal.h>
#include <QRectF>

// 三遍分层（P4）：Z 序由层决定而不是产出次序。当前迁移批次全部落 Cell 层
// （叶片之间无重叠，层序与旧落笔次序等价）；P5 收编并联时复接竖线落 Below、
// 装饰/锚点落 Above，机制已经在这条路径上跑着。
enum LdCellLayer {
    LD_LAYER_BELOW = 0,
    LD_LAYER_CELL  = 1,
    LD_LAYER_ABOVE = 2,
    LD_LAYER_COUNT = 3
};

// ---- P5 布局包围盒：容器几何由子树推出（CODESYS Formation/BoxTreePainter 同原理）----
// LdBuildBounds 一趟递归产出宽度（列口径）与高度（POS_HEIGHT 行 / 字符行双口径），
// 喂养并联同时产出车道行分配。它是"三处版面必须同源"的统一出处：CountWidth /
// CountHeight 的并联入口拿它做双算对拍（诊断），并联 cell 拿它做落笔口径。
// 不含树指针：嵌套并联的结论已被逐层折算进 wCols/hRows。能量预推不在这里
// （走独立的模型递归 LdElemPowAfter，见 draw.cpp）。
struct LdBounds {
    int wCols{0};          // 块占宽（列口径，与 CountWidthOfElement 同）
    int hRows{0};          // 块占高（POS_HEIGHT 行口径，与 CountHeightOfElement 同）
    int hChar{0};          // 块占高（字符行口径；喂养车道带推高用）
    // ---- 喂养并联（kind=Feed；普通并联时 boxCol=-1）----
    int laneBase{0};       // 布局到此处的车道分配基线（落笔前恢复：DrawElement
                           // 的喂养分支读 m_feedLaneBase，落笔期无人步进它）
    int boxCol{-1};        // 方块起列（绝对列 = qMax(soFar, FEED_LEG_COL+maxBranchW)）
    int boxCols{0};        // 方块列宽（InsnBoxCols）
    int maxBranchW{0};     // 支路最大宽（列；= legCols）
    int branchN{0};        // 支路数（p->count-1 截 LD_FEED_MAX_LEGS）
    int branchW[LD_FEED_MAX_LEGS]{};   // 各支路宽（列；收线起点/双算对拍）
    int laneCount{0};      // 参与车道分配的腿数
    int laneRow[LD_FEED_MAX_LEGS]{};   // 每腿车道行（字符行，相对梯级起点 cy0）
    int pinRow[LD_FEED_MAX_LEGS]{};    // 每腿引脚行
};

struct LdCell {
    int       which{0};        // ELEM_* 类型码
    ElemLeaf *leaf{nullptr};   // 模型指针（命中/选中的键；并联容器为 nullptr）
    void     *parallel{nullptr}; // ELEM_PARALLEL_SUBCKT：ElemSubcktParallel*（落笔委托用）
    LdBounds  par;             // 并联容器几何（P5；which==PARALLEL 时有意义）
    int       cx{0};           // 布局落笔起点：字符列（与旧游标同一口径）
    int       cy{0};           // 字符行（**绝对**行号，含表头位移，与旧走查一致）
    int       advC{0};         // 本 cell 让游标推进的物理字符数（对拍诊断用）
    unsigned char layer{LD_LAYER_CELL};
    // ---- 指令盒族：布局期算出的列几何（与 DrawLeafBody 里 box* 局部量同源）----
    int boxCols{0};            // 登记列数
    int boxPhysW{0};           // 物理宽度（字符）
    int boxStartCx{0};         // 物理起点（字符列 = 布局期的 cx）
    int boxGxFirst{-1};        // 首列逻辑号
    int boxRows{0};            // 行数（InsnBoxRows）
    // ---- 命中/矩阵口径（与旧 DrawLeafBody 尾部登记同一算式；P6 由布局接登记）----
    int gx{-1}, gy{-1};        // 登记格（指令盒取末格为锚）
    QRectF bounds;             // px 外接框（内容坐标；盒=框本体，其余=格宽）
    // ---- 行尾族（JMP/LBL/RET，B-3）：本 cell 之前的补格逻辑列区间 [padGx0, padGx1)
    // —— 布局复刻 DrawEndOfLine 的补格走法；补格的矩阵登记（ELEM_PADDING）
    // 由 CommitRungMatrix 提交（落笔期由 DrawEndOfLine 重画走线）----
    int padGx0{-1}, padGx1{-1};
};

// ---- 诊断计数（--shot 探针 ld_layout_active 读；见 export.h LdLayoutGetStats）----
extern unsigned LdDiagLayoutsBuilt;     // 布局重建次数
extern unsigned LdDiagCellsEmitted;     // cell 产出数
extern unsigned LdDiagAdvanceMismatch;  // 推进对拍失配次数（必须 0）
extern unsigned LdDiagPowMismatch;      // 能量返回值对拍失配次数（必须 0）
extern unsigned LdDiagBoundsMismatch;   // P5 包围盒双算对拍失配次数（必须 0）
extern unsigned LdDiagEnInactive;       // F1 EN=FALSE 灰显的引脚文本行数（信息量）

// LD_LAYOUT：布局引擎档位。0=全旧路径；1=仅触点/线圈/占位符；2=+短接/断开/
// 注释/边沿触点；3=+指令盒族与行尾族（JMP/LBL/RET）；4=+并联容器（默认；
// 几何由 LdBuildBounds 推出，落笔整块委托 DrawElement）。整级判定，级内不混用。
int LdEnvLayoutLevel();
// LD_BOUNDS：P5 包围盒对拍的诊断开关（默认 1：只报诊断；0=关）。
int LdEnvBoundsDiag();
// LD_BRACE：P7-1 并联复接竖线，两档对齐 CODESYS NWLBraceConnectorCell。档位
// 判据＝对方 UseParallelLines（BoxTreePainter.cs:3236-3248）：!_bAlwaysSingleBranchLine
// && Mode != 0 —— 触点/普通并联是 OR（Mode 0）画单线，box 并联（SCE，Mode != 0）
// 才画双线。我方并联全为 OR 语义 ⇒ 默认 0=单线档（2026-10-10 用户按实机截图
// 改判"垂直并行线是一条线"；A-1 的"默认 1"漏读了 Mode==0 分支）；双线档留作
// 观察档（LD_BRACE=1）供未来 SCE 形态：
// 0=单线档（对方 !_bDoubled：括号中心一根竖线，离线 1px/带电 3px）；
// 1=双线档（对方 _bDoubled：离线轮廓＝主线+副线+收口，带电实心填充）。
int LdEnvParallelBrace();
// LD_CONTACT_CHAR：P7-2 触点修饰符单字符化（CODESYS Negation2→'/'；默认 1，
// A-1 起放开；0=走斜线）。
int LdEnvContactChar();

#endif // LDCELL_H
