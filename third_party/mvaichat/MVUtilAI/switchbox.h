#ifndef SWITCHBOX_H
#define SWITCHBOX_H
#include <QWidget>
#include "MVUtilGlobal.hpp"
#include <QPropertyAnimation>

class  MVUTIL_EXPORT SwitchBox : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(bool checked READ isChecked WRITE setChecked)
    Q_PROPERTY(QString text READ text WRITE setText)
    Q_PROPERTY(qreal offset READ offset WRITE setOffset)
    Q_PROPERTY(QColor onBgColor READ onBgColor WRITE setOnBgColor)
    Q_PROPERTY(QColor onTextColor READ onTextColor WRITE setOnTextColor)
    Q_PROPERTY(QColor offBgColor READ offBgColor WRITE setOffBgColor)
    Q_PROPERTY(QColor offTextColor READ offTextColor WRITE setOffTextColor)
public:
    explicit SwitchBox(QWidget* parent=nullptr);
    explicit SwitchBox(const QString& text, QWidget* parent=nullptr);
    QSize sizeHint()const override;
    QSize minimumSizeHint()const override;
    bool isChecked()const{return _checked;}
    void setToggled(bool checked);
    void setChecked(bool checked);
    QString text()const{return _text;}
    void setText(const QString& text){_text=text;update();}
    qreal offset()const{return _offset;}
    void setOffset(qreal offset);
    QColor onBgColor()const{return _onBgColor;}
    void setOnBgColor(const QColor& color){_onBgColor=color;update();}
    QColor onTextColor()const{return _onTextColor;}
    void setOnTextColor(const QColor& color){_onTextColor=color;update();}
    QColor offBgColor()const{return _offBgColor;}
    void setOffBgColor(const QColor& color){_offBgColor=color;update();}
    QColor offTextColor()const{return _offTextColor;}
    void setOffTextColor(const QColor& color){_offTextColor=color;update();}
    void setSheetStyle(const QColor& onBgColor,const QColor& onTextColor,
                       const QColor& offBgColor,const QColor& offTextColor);
protected:
    void paintEvent(QPaintEvent* event)override;
    void mousePressEvent(QMouseEvent* event)override;
    void keyPressEvent(QKeyEvent* event)override;
    void enterEvent(QEnterEvent* event)override;
    void leaveEvent(QEvent* event)override;
private:
    bool _checked{false};
    bool _hover{false};
    qreal _offset{0.0};
    QString _text;
    QPropertyAnimation* _animation{nullptr};
    QColor _onBgColor{76,175,80};
    QColor _onTextColor{255,255,255};
    QColor _offBgColor{189,189,189};
    QColor _offTextColor{66,66,66};
Q_SIGNALS:
    void toggled(bool checked);
    void clicked();
};
#endif
