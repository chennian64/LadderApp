#ifndef MOPENGLDIALOG_H
#define MOPENGLDIALOG_H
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
class MVUTIL_EXPORT MOpenGLDialog : public QDialog
{
    Q_OBJECT
public:
    explicit MOpenGLDialog(QDialog* dlg,bool setSize=true,bool deleteCenter=true,QWidget *parent=nullptr);
    ~MOpenGLDialog();
    // 按当前系统色刷新标题栏窗口控制按钮图标，供主题切换时调用
    void updateSystemButtonIcons();
protected:
    void showEvent(QShowEvent *event) override;
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent* event) override;
    void done(int) override;
private:
    void setupUi();
    qreal frameBorderThickness() const;
    void maxResize();
private:
    Ui::TitleBar *tui{nullptr};
    QDialog* _centerWidget{nullptr};
    bool _isInit{false};
    bool _isClosing{false};
    bool _setSize{true};
    bool _deleteCenter{true};
    QWK::WidgetWindowAgent* _agent{nullptr};
    QVBoxLayout* _frameBox{nullptr};
    // 窗框留白必须为 0（与 MWindow/MDialog/MRunDialog 一致）。三维显示窗等 3D
    // 弹窗都走这个外壳：只要 frame 上留 1px，标题栏按钮和内容就会和系统窗口
    // 边框之间露出一条 1px 的浅色缝（"边框左边有间隙"就是这条），最大化前后
    // 还会跳一下。QWK 的可缩放命中区与这个留白无关，另外三个外壳同样留 0。
    const qint32 _resizeBorderSize{0};
};

#endif // MOPENGLDIALOG_H
