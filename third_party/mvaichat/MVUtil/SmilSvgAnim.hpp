#ifndef SMILSVGANIM_HPP
#define SMILSVGANIM_HPP
#include <QByteArray>
#include <QPixmap>
#include <QRectF>
#include <QScopedPointer>
#include <QSize>
#include "MVUtilGlobal.hpp"

class QPainter;

// QSvgRenderer 不支持 SMIL，这里实现本工程手写 SVG 动画用到的子集：
// animate（数值/颜色属性，含 calcMode=discrete/spline 近似）、animateTransform
// （translate/rotate/scale）、animateMotion（mpath + keyPoints，缺省沿路径匀速）；
// 支持 values/keyTimes/dur/begin（负值为相位偏移）/repeatCount=indefinite。
// <style> 里的 CSS 规则在解析期烘焙成内联表现属性，绕开 QtSvg 的 <style> 兼容问题。
// 用法：load() 一次，之后每帧 render()（内部按时间序列化整棵文档再交给 QSvgRenderer）。
class MVUTIL_EXPORT SmilSvgAnim
{
public:
    SmilSvgAnim();
    ~SmilSvgAnim();
    SmilSvgAnim(const SmilSvgAnim&) = delete;
    SmilSvgAnim& operator=(const SmilSvgAnim&) = delete;

    // 解析 SVG（含 CSS 烘焙与 animateMotion 路径解析）。重复调用会重置为新媒体。
    bool load(const QByteArray& xml);
    bool isValid() const;

    // 逻辑像素尺寸：优先 width/height，否则 viewBox 尺寸
    QSize defaultSize() const;
    QRectF viewBox() const;

    // 渲染 tMs 时刻的画面到 target（painter 的逻辑坐标；dpr 由 painter 自行处理）
    void render(QPainter* painter, const QRectF& target, double tMs) const;
    // 便捷封装：渲染到 pixelSize 像素、dpr 缩放的透明 pixmap
    QPixmap renderPixmap(const QSize& pixelSize, qreal dpr, double tMs) const;

private:
    struct Impl;
    QScopedPointer<Impl> d;
};

#endif // SMILSVGANIM_HPP
