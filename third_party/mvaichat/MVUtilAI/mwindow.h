#ifndef MWINDOW_H
#define MWINDOW_H
#include <QtWidgets/QDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QVBoxLayout>
#include <QMainWindow>
#include "MVUtilGlobal.hpp"
namespace Ui {
class TitleBar;
}
namespace QWK {
class WidgetWindowAgent;
}
class MVUTIL_EXPORT MWindow : public QWidget
{
    Q_OBJECT
public:
    explicit MWindow(QMainWindow* mainWindow);
    ~MWindow();
    QMainWindow* getCenterWidget()const{return _centerWidget;}
    static void showWindow(bool show);
    // 按当前系统色刷新标题栏窗口控制按钮图标，供主题切换时调用
    void updateSystemButtonIcons();
protected:
    void showEvent(QShowEvent *event) override;
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent* event) override;
private:
    void setupUi();
private:
    Ui::TitleBar *tui{nullptr};
    QWK::WidgetWindowAgent* _agent{nullptr};
    QMainWindow* _centerWidget{nullptr};
    bool _isInit{false};
    bool _isClosing{false};
    QVBoxLayout* _frameBox{nullptr};
    static MWindow* _thisWindow;
    QFrame* _frame{nullptr};
};

#endif // MWINDOW_H
