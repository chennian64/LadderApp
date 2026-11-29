#ifndef MRUNDIALOG_H
#define MRUNDIALOG_H
#include <QtWidgets/QDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QVBoxLayout>
#include "MVUtilGlobal.hpp"
namespace Ui {
class TitleBar;
}
namespace QWK {
class WidgetWindowAgent;
}
class MVUTIL_EXPORT MRunDialog : public QDialog
{
    Q_OBJECT
public:
    explicit MRunDialog(QDialog* dlg,QWidget* runMenu,
                        bool keepIcon=false,qint32 maxSize=32,
                        bool deleteCenter=true,bool fast=false,
                        QWidget *parent=nullptr);
    ~MRunDialog();
    void setTitle(const QString& title);
    // 按当前系统色刷新标题栏窗口控制按钮图标，供主题切换时调用
    void updateSystemButtonIcons();
protected:
    void showEvent(QShowEvent *event) override;
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent* event) override;
    void done(int) override;
private:
    void setupUi();
private:
    Ui::TitleBar *tui{nullptr};
    QWK::WidgetWindowAgent* _agent{nullptr};
    QDialog* _centerWidget{nullptr};
    QWidget* _runMenu{nullptr};
    bool _isInit{false};
    bool _isClosing{false};
    QVBoxLayout* _frameBox{nullptr};
    bool _keepIcon{false};
    qint32 _toolBarMaxSize{32};
    bool _deleteCenter{true};
};

#endif // MRUNDIALOG_H
