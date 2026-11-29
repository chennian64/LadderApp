#ifndef CLOSEBUTTON_H
#define CLOSEBUTTON_H

#include <QPushButton>

class CloseButton : public QPushButton
{
    Q_OBJECT
public:
    explicit CloseButton(QWidget *parent = nullptr);
    explicit CloseButton(const QString &text, QWidget *parent = nullptr);
    void setUpIcon(const QIcon &icon, const QIcon &iconHover, const QIcon &iconPressed);
protected:
    bool event(QEvent *event) override;
private:
    QIcon _image;
    QIcon _imageHover;
    QIcon _imagePressed;
};

#endif // CLOSEBUTTON_H
