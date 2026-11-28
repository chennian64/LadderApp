#ifndef LDLayout_H
#define LDLayout_H
// ---- LdRungLayout：一个梯级的布局产物（P2/P3，2026-10-08 绘制管线改造）----
// 布局半程的产出 + 按梯级缓存（P3）：
//   键 = 梯级指针 + 全局纪元（DrawWidget::LayoutEpoch()，含内容版本与几何相关
//   全局量）。纪元不符或梯级换指针 → 重建该级；命中则跳过量宽/量高/走查，
//   落笔只读产物（P3：重绘不再 O(模型) 走查）。
//
// 落笔半程（PaintRungLayout）恢复 curCols 后按层遍历 cells —— 布局清单是
// 唯一几何出处，命中/选中/插入的换算以后都从这里接（P6）。
#include "ldcell.h"
#include <vector>

struct LdRungLayout {
    const void *key{nullptr};    // 梯级指针（ElemSubcktSeries*；模型重建后失配）
    quint64     epoch{0};        // 布局时的全局纪元（DrawWidget::LayoutEpoch()）
    int         rungIndex{-1};
    int         topRow{-1};      // 梯级体起始绝对字符行（rh.bodyTopRow；上方梯级高度变了必须重建）
    int         heightRows{0};   // 梯级体高（行，CountHeightOfElement 口径）
    int         endCx{0};        // 走查终了游标（宽度口径，与 CountWidthOfElement 对拍）
    bool        valid{false};
    bool        bailed{false};   // 走查撞见未迁移结构（并联/JMP 族）→ 本帧回退旧路径
    int         curCols[DISPLAY_MATRIX_X_SIZE + 1]{};  // 布局期列宽表（落笔前恢复）
    // ---- P5 种子：包围盒表（见规划 3.2 的"包围盒表"）----
    // 本轮先产出数据模型与逐级汇总（内容盒 + 进出点）；并联/喂养容器盒的
    // 收编（替换旧算法）待并联入 cell 的批次，届时由这里换血，消费方不动。
    QRectF      box;             // 梯级体内容盒（px，内容坐标）
    QPointF     inPt, outPt;     // 能量进/出点（px）
    int         boundsNodes{0};  // 盒成分数（= cells 数，逐级汇总口径）
    std::vector<LdCell> cells;

    void reset()
    {
        key = nullptr; epoch = 0; rungIndex = -1; topRow = -1; heightRows = 0; endCx = 0;
        valid = false; bailed = false;
        box = QRectF(); inPt = outPt = QPointF(); boundsNodes = 0;
        cells.clear();   // 保留容量：布局按级重建是热路径
    }
};

#endif // LDLayout_H
