#include "shadowwidget.h"
#include <QPainter>
#include <QPixmap>
#include <QTimer>
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
#include <cmath>
#endif
void CustomShadowEffect::_drawExponentialBlur(QImage& image,const quint16& qRadius)
{
    if (qRadius<1)
        return;
    image=image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    qint32 alpha=(int)((1<<_aprec)*(1.0f-std::exp(-2.3f/(qRadius+1.f))));
    qint32 height=image.height();
    qint32 width=image.width();
    for(qint32 row=0;row<height;row++){
        _drawRowBlur(image,row,alpha);
    }
    for(qint32 col=0;col<width;col++){
        _drawColumnBlur(image,col,alpha);
    }
}

void CustomShadowEffect::_drawRowBlur(QImage& image,const qint32& row,const qint32& alpha)
{
    qint32 zR,zG,zB,zA;
    QRgb* ptr=(QRgb*)image.scanLine(row);
    qint32 width=image.width();
    zR=*((unsigned char*)ptr)<<_zprec;
    zG=*((unsigned char*)ptr+1)<<_zprec;
    zB=*((unsigned char*)ptr+2)<<_zprec;
    zA=*((unsigned char*)ptr+3)<<_zprec;
    for(qint32 index=0;index<width;index++){
        _drawInnerBlur((unsigned char*)&ptr[index],zR,zG,zB,zA,alpha);
    }
    for(qint32 index=width-2;index>=0;index--){
        _drawInnerBlur((unsigned char*)&ptr[index],zR,zG,zB,zA,alpha);
    }
}

void CustomShadowEffect::_drawColumnBlur(QImage& image,const int& column,const int& alpha)
{
    qint32 zR, zG, zB, zA;
    QRgb* ptr=(QRgb*)image.bits();
    ptr+=column;
    qint32 height=image.height();
    qint32 width=image.width();
    zR=*((unsigned char*)ptr)<<_zprec;
    zG=*((unsigned char*)ptr+1)<<_zprec;
    zB=*((unsigned char*)ptr+2)<<_zprec;
    zA=*((unsigned char*)ptr+3)<<_zprec;
    for(qint32 index=width;index<(height-1)*width;index+=width){
        _drawInnerBlur((unsigned char*)&ptr[index],zR,zG,zB,zA,alpha);
    }
    for(qint32 index=(height-2)*width;index>=0;index-=width){
        _drawInnerBlur((unsigned char*)&ptr[index],zR,zG,zB,zA,alpha);
    }
}

void CustomShadowEffect::_drawInnerBlur(unsigned char* bptr,qint32& zR,qint32& zG,qint32& zB,qint32& zA,qint32 alpha)
{
    qint32 R,G,B,A;
    R=*bptr;
    G=*(bptr+1);
    B=*(bptr+2);
    A=*(bptr+3);
    zR+=(alpha*((R<<_zprec)-zR))>>_aprec;
    zG+=(alpha*((G<<_zprec)-zG))>>_aprec;
    zB+=(alpha*((B<<_zprec)-zB))>>_aprec;
    zA+=(alpha*((A<<_zprec)-zA))>>_aprec;
    *bptr=zR>>_zprec;
    *(bptr+1)=zG>>_zprec;
    *(bptr+2)=zB>>_zprec;
    *(bptr+3)=zA>>_zprec;
}

CustomShadowEffect::CustomShadowEffect(QObject *parent) :
    QGraphicsEffect(parent),
    _distance(0.0f),
    _blurRadius(10.0f),
    _color(0,0,0,80),
    _shadowDirty(false)
{
    _resizeTimer=new QTimer(this);
    _resizeTimer->setSingleShot(true);
    _resizeTimer->setInterval(50);
    connect(_resizeTimer,&QTimer::timeout,this,[this](){
        if(_shadowDirty){
            shadowUpdate();
            _shadowDirty=false;
        }
    });
}
void CustomShadowEffect::shadowUpdate()
{
    _pixmap=QPixmap();
    update();
}
void CustomShadowEffect::sourceChanged(ChangeFlags flags){
  QGraphicsEffect::sourceChanged(flags);
  if(flags&(SourceInvalidated|SourceBoundingRectChanged)) {
      _resizeTimer->start();
      _shadowDirty=true;
  }
}
QImage CustomShadowEffect::drawEffect()
{
    QSize szi(_pixmap.size().width(),_pixmap.size().height());
    QImage tmp(szi,QImage::Format_ARGB32_Premultiplied);
    tmp.fill(0);
    QPainter tmpPainter(&tmp);
    tmpPainter.setCompositionMode(QPainter::CompositionMode_Source);
    tmpPainter.drawPixmap(QPointF(0,0),_pixmap);
    tmpPainter.end();
    _drawExponentialBlur(tmp,blurRadius());
    tmpPainter.begin(&tmp);
    tmpPainter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    tmpPainter.fillRect(tmp.rect(),color());
    tmpPainter.end();
    return tmp;
}
void CustomShadowEffect::draw(QPainter* painter)
{
    qreal delta=blurRadius()+distance();
    if(delta<=0){
        drawSource(painter);
        return;
    }
    QRectF srcRect = sourceBoundingRect(Qt::DeviceCoordinates);
    QSize currentSize = srcRect.size().toSize();
    if (!_pixmap.isNull() && _pixmap.size() != currentSize) {
        _pixmap = QPixmap();
    }
    if(_pixmap.isNull()){
        if (_resizeTimer->isActive()) {
            drawSource(painter);
            return;
        }
        PixmapPadMode mode=QGraphicsEffect::PadToEffectiveBoundingRect;
        _pixmap=sourcePixmap(Qt::DeviceCoordinates,&_offset,mode);
        _image=drawEffect();
    }
    if(_pixmap.isNull())
        return;
    if(_offset.x()<0)
        _offset.setX(0);
    if(_offset.y()<0)
        _offset.setY(0);
    painter->drawImage(_offset,_image);
    drawSource(painter);
}
QRectF CustomShadowEffect::boundingRectFor(const QRectF& rect) const
{
    // auto delta=blurRadius()+distance();
    // return rect.united(rect.adjusted(delta,delta,delta,delta));
    return rect;
}
