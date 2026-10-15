#pragma once
// 打印/导出的"保留区"：把场景里的内容矩形换算成导出位图的像素坐标。
//
// 为什么放在打印这一步：CODESYS 的 PrintAvoidElementsCut 是按**元素**排切线的
// （decompiled NWLEditor 的 Options.cs:1100-1148），而我方原先只有"按像素找空行"
// 那一条判据 —— 空行判据会把两个字之间的空隙当成空地，于是切线正好切进一行文字里。
// 拿到元素矩形就能按坐标判：`PaginateGraph(..., keepOut)` 里优先走坐标判据，
// 没给矩形表才退回像素探针（默认输出逐字节不变）。
//
// 映射必须与 RenderFullCanvas 里那一次 `scene->render(&p, imgRect, src, IgnoreAspectRatio)`
// 完全同式：源矩形 src、缩放 scale、左上角为原点 —— 算错一处就会出现"避让判据看着
// 图形在左边、实际画在右边"的错位（画布命中判据的同一家族问题）。
#include <QGraphicsScene>
#include <QRect>
#include <QRectF>
#include <QVector>

namespace ladderapp {

// scene 的可见内容矩形（场景坐标）-> 位图像素坐标的保留区表。
// 只收**顶层图元**：子图元（引脚、角标、连线端点标记）本来就落在父图元的框里，
// 收进来只会把空地挤没。
inline QVector<QRect> SceneKeepOutRects(QGraphicsScene* scene, const QRectF& src,
                                        qreal scale)
{
    QVector<QRect> out;
    if (scene == nullptr || src.isEmpty() || scale <= 0.0) return out;
    for (QGraphicsItem* it : scene->items()) {
        if (it == nullptr || it->parentItem() != nullptr || !it->isVisible()) continue;
        const QRectF r = it->sceneBoundingRect();
        if (r.isEmpty()) continue;
        const QPointF tl = (r.topLeft() - src.topLeft()) * scale;
        const QPointF br = (r.bottomRight() - src.topLeft()) * scale;
        const QRect px(QPoint(int(tl.x()), int(tl.y())),
                       QPoint(int(br.x()), int(br.y())));
        out.append(px.adjusted(0, 0, 1, 1));   // 像素闭区间 -> +1，免得把右/下边缘挤掉
    }
    return out;
}

} // namespace ladderapp
