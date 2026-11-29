#ifndef INPUTTEXTDIALOG_H
#define INPUTTEXTDIALOG_H

#include <QDialog>
#include "MVUtilAIGlobal.hpp"
namespace Ui {
class InputTextDialog;
}

class MVUTILAI_EXPORT InputTextDialog : public QDialog
{
    Q_OBJECT

public:
    explicit InputTextDialog(const QString& text,QWidget *parent = nullptr);
    ~InputTextDialog();
    QString getText()const{return _text;}

    // 重写 accept() — 确保在对话框关闭前先缓存文本，
    // 避免 auto-connect (on_buttonBox_accepted) 晚于 accept() 执行导致 getText() 返回空
    void accept() override;

private:
    Ui::InputTextDialog *ui;
    QString _text;
};

#endif // INPUTTEXTDIALOG_H
