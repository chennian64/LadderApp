#ifndef SHADOWWIDGET_H
#define SHADOWWIDGET_H
#include <QGraphicsDropShadowEffect>
#include <QGraphicsEffect>
#include "MVUtilGlobal.hpp"
class MVUTIL_EXPORT CustomShadowEffect : public QGraphicsEffect
{
    Q_OBJECT
public:
    explicit CustomShadowEffect(QObject *parent = 0);

    void draw(QPainter* painter) override;

    QImage drawEffect();

    QRectF boundingRectFor(const QRectF& rect) const override;

    inline void setDistance(qreal distance) { _distance = distance; updateBoundingRect(); }
    inline qreal distance() const { return _distance; }

    inline void setBlurRadius(qreal blurRadius) { _blurRadius = blurRadius; updateBoundingRect(); }
    inline qreal blurRadius() const { return _blurRadius; }

    inline void setColor(const QColor& color) { _color = color; }
    inline QColor color() const { return _color; }

    void sourceChanged(ChangeFlags flags) override;

    void shadowUpdate();

private:
    void _drawExponentialBlur(QImage& image,const quint16& qRadius);
    void _drawRowBlur(QImage& image,const qint32& row,const qint32& alpha);
    void _drawColumnBlur(QImage& image,const qint32& column,const qint32& alpha);
    void _drawInnerBlur(unsigned char* bptr,qint32& zR,qint32& zG,qint32& zB,qint32& zA,qint32 alpha);
private:
    qreal  _distance;
    qreal  _blurRadius;
    QColor _color;
    qint32 _aprec{12};
    qint32 _zprec{7};
    QPixmap _pixmap;
    QImage _image;
    QPoint _offset;
    QTimer* _resizeTimer;
    bool _shadowDirty;
};
#endif // SHADOWWIDGET_H
