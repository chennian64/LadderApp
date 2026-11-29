#include "closebutton.h"
#include <QEvent>
CloseButton::CloseButton(QWidget *parent) : QPushButton(parent)
{
}
CloseButton::CloseButton(const QString &text,QWidget *parent) : QPushButton(text,parent)
{
}
void CloseButton::setUpIcon(const QIcon &icon,const QIcon &iconHover, const QIcon &iconPressed)
{
    _image=icon;
    _imageHover=iconHover;
    _imagePressed=iconPressed;
    setIcon(icon);
}
bool CloseButton::event(QEvent *event)
{
    switch(event->type()){
    case QEvent::Enter:
        setIcon(_imageHover);
        break;
    case QEvent::Leave:
        setIcon(_image);
        break;
    case QEvent::MouseButtonPress:
        setIcon(_imagePressed);
        break;
    case QEvent::MouseButtonRelease:
        setIcon(_imageHover);
        break;
    default:
        break;
    }
    return QPushButton::event(event);
}
