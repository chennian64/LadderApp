#ifndef MDIALOG_H
#define MDIALOG_H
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
class QFrame;
class QPushButton;
class MVUTIL_EXPORT MDialog : public QDialog
{
    Q_OBJECT
public:
    explicit MDialog(QDialog* dlg,bool setSize=true,bool deleteCenter=true,QWidget *parent=nullptr);
    ~MDialog();
    void setTitleBarCustomButton(QPushButton* btn);
    void addTitleBarCustomButton(QPushButton* btn);
    // Insert a button right after the leading icon (i.e. before the title text) for
    // page-level toggles such as the sidebar collapse; window controls stay on the far right.
    // The button carries its own icon/tooltip.
    void addTitleBarButtonAfterIcon(QPushButton* btn,const QSize& size=QSize(32,28));
    // 按当前系统色刷新标题栏窗口控制按钮（最小化/最大化/还原/关闭）图标，供主题切换时调用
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
    bool _isInit{false};
    bool _setSize{true};
    bool _deleteCenter{true};
    QVBoxLayout* _frameBox{nullptr};
    QFrame* _dialogFrame{nullptr};
    bool _isClosing{false};
};
#endif // MDIALOG_H
