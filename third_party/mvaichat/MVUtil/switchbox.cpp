#include "switchbox.h"
#include <QPainter>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QApplication>
SwitchBox::SwitchBox(QWidget* parent)
    : QWidget(parent)
{
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setFixedHeight(22);
    setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    _animation=new QPropertyAnimation(this,"offset",this);
    _animation->setDuration(150);
    _animation->setEasingCurve(QEasingCurve::InOutCubic);
}
SwitchBox::SwitchBox(const QString& text, QWidget* parent)
    : SwitchBox(parent)
{
    _text=text;
}
QSize SwitchBox::sizeHint()const
{
    QFontMetrics fm(font());
    int textWidth=_text.isEmpty()?0:fm.horizontalAdvance(_text)+8;
    return QSize(32+textWidth,22);
}
QSize SwitchBox::minimumSizeHint()const
{
    return QSize(32,22);
}
void SwitchBox::setToggled(bool checked)
{
    if(_checked!=checked){
        _checked=checked;
        _animation->stop();
        _animation->setStartValue(_offset);
        _animation->setEndValue(checked?1.0:0.0);
        _animation->start();
        Q_EMIT toggled(checked);
        update();
    }
}
void SwitchBox::setChecked(bool checked)
{
    if(_checked!=checked){
        _checked=checked;
        _offset=checked?1.0:0.0;
        update();
    }
}
void SwitchBox::setOffset(qreal offset)
{
    if(!qFuzzyCompare(_offset,offset)){
        _offset=offset;
        update();
    }
}
void SwitchBox::setSheetStyle(const QColor& onBgColor,const QColor& onTextColor,
                              const QColor& offBgColor,const QColor& offTextColor)
{
    _onBgColor=onBgColor;
    _onTextColor=onTextColor;
    _offBgColor=offBgColor;
    _offTextColor=offTextColor;
    update();
}
void SwitchBox::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    int w=width();
    int h=height();
    int margin=2;
    int switchWidth=qMin(32,w-(margin*2));
    int switchHeight=h-(margin*2);
    int switchX=margin;
    int switchY=margin;
    QColor bgColor,thumbColor,textColor;
    QColor onColor=_onBgColor;
    QColor offColor=_offBgColor;
    QColor thumbOnColor(255,255,255);
    QColor thumbOffColor(255,255,255);
    if(_checked){
        bgColor=onColor;
        thumbColor=thumbOnColor;
        textColor=_onTextColor;
    }else{
        bgColor=offColor;
        thumbColor=thumbOffColor;
        textColor=_offTextColor;
    }
    if(_hover){
        if(_checked)
            bgColor=bgColor.lighter(110);
        else
            bgColor=bgColor.darker(110);
    }
    if(!isEnabled()){
        bgColor=bgColor.darker(150);
        textColor=textColor.darker(150);
    }
    painter.setPen(Qt::NoPen);
    painter.setBrush(bgColor);
    painter.drawRoundedRect(switchX,switchY,switchWidth,switchHeight,switchHeight/2,switchHeight/2);
    int thumbSize=switchHeight-6;
    int thumbX=switchX+3+static_cast<int>(_offset*(switchWidth-thumbSize-6));
    int thumbY=switchY+3;
    painter.setBrush(thumbColor);
    painter.drawEllipse(thumbX,thumbY,thumbSize,thumbSize);
    if(!_text.isEmpty()){
        painter.setPen(textColor);
        QFont f=font();
        painter.setFont(f);
        QFontMetrics fm(f);
        int textX=switchX+switchWidth+6;
        int textY=(h+fm.ascent()-fm.descent())/2;
        painter.drawText(textX,textY,_text);
    }
    if(hasFocus()){
        QPen focusPen(palette().highlight(),2);
        focusPen.setStyle(Qt::DotLine);
        painter.setPen(focusPen);
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(1,1,w-2,h-2,4,4);
    }
}
void SwitchBox::mousePressEvent(QMouseEvent* event)
{
    if(event->button()==Qt::LeftButton&&isEnabled()){
        setToggled(!_checked);
        Q_EMIT clicked();
    }
    QWidget::mousePressEvent(event);
}
void SwitchBox::keyPressEvent(QKeyEvent* event)
{
    if(event->key()==Qt::Key_Space||event->key()==Qt::Key_Return){
        setToggled(!_checked);
        Q_EMIT clicked();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}
void SwitchBox::enterEvent(QEnterEvent* event)
{
    Q_UNUSED(event)
    _hover=true;
    update();
}
void SwitchBox::leaveEvent(QEvent* event)
{
    Q_UNUSED(event)
    _hover=false;
    update();
}
