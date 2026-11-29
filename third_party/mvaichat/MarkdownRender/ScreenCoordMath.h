#ifndef SCREENCOORDMATH_H
#define SCREENCOORDMATH_H

#include <QPoint>
#include <QRect>
#include <QSize>
#include <QtGlobal>

// 屏幕坐标换算的纯数学部分（不依赖 QScreen，便于单元测试直接覆盖真实代码）。
//
// ── Qt High-DPI 模型（Qt 6：qscreen.cpp QScreenPrivate::updateGeometry、
//    qhighdpiscaling_p.h scaleAndOrigin / QHighDpi::scale(pos, f, origin)）──
//   QScreen::geometry() = (原生左上角 O, 原生尺寸 / dpr)   ← 屏幕原点不缩放，只有尺寸被除
//   逻辑点 L → 原生物理点 N：N = O + (L - O) * dpr
// dpr 只作用于「相对本屏左上角的偏移量」。若写成 N = L * dpr，在 O ≠ 0 且 dpr ≠ 1
// （被缩放的副屏）时会整体偏移 O * (dpr - 1) 像素 —— 主屏 O = (0,0) 会掩盖这个错误。
namespace ScreenCoordMath {

// 该屏在虚拟桌面上的原生物理矩形。尺寸由逻辑尺寸 × dpr 还原，最多差 1px：
// Qt 公开 API 只暴露取整后的逻辑尺寸（如 2560@150% → 逻辑 1707 → 1707×1.5 = 2561）。
inline QRect nativeScreenRect(const QRect& logicalGeometry, qreal dpr)
{
    return QRect(logicalGeometry.topLeft(),
                 QSize(qRound(logicalGeometry.width() * dpr),
                       qRound(logicalGeometry.height() * dpr)));
}

// 屏内比例 [0.0, 1.0] → 全局原生物理像素
inline QPoint ratioToNative(const QRect& logicalGeometry, qreal dpr, double rx, double ry)
{
    const QPoint origin = logicalGeometry.topLeft();
    return QPoint(origin.x() + qRound(rx * logicalGeometry.width() * dpr),
                  origin.y() + qRound(ry * logicalGeometry.height() * dpr));
}

// 全局原生物理像素 → 屏内比例（ratioToNative 的逆运算）
inline double nativeToRatioX(const QRect& logicalGeometry, qreal dpr, double nativeX)
{
    return (nativeX - logicalGeometry.x()) / (dpr * logicalGeometry.width());
}

inline double nativeToRatioY(const QRect& logicalGeometry, qreal dpr, double nativeY)
{
    return (nativeY - logicalGeometry.y()) / (dpr * logicalGeometry.height());
}

// 全局原生物理点是否落在该屏内
inline bool nativeRectContains(const QRect& logicalGeometry, qreal dpr, const QPoint& p)
{
    return nativeScreenRect(logicalGeometry, dpr).contains(p);
}

} // namespace ScreenCoordMath

#endif // SCREENCOORDMATH_H
