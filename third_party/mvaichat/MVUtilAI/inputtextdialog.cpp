#include "inputtextdialog.h"
#include "ui_inputtextdialog.h"
#include "SvgLoader.hpp"
#include <QPushButton>
InputTextDialog::InputTextDialog(const QString& text,QWidget *parent) :
    QDialog(parent),
    ui(new Ui::InputTextDialog)
{
    ui->setupUi(this);
    Qt::WindowFlags flags=Qt::Dialog;
    flags |=Qt::WindowCloseButtonHint;
    setWindowFlags(flags);
    ui->buttonBox->button(QDialogButtonBox::Ok)->setIcon(SVGLoader::getPixmapSystem(":/res/svg/confirm.svg"));
    ui->buttonBox->button(QDialogButtonBox::Cancel)->setIcon(SVGLoader::getPixmapSystem(":/res/svg/cancel.svg"));
    ui->inputName->setText(text);
}

InputTextDialog::~InputTextDialog()
{
    delete ui;
}

void InputTextDialog::accept()
{
    _text = ui->inputName->text();
    QDialog::accept();
}
