#pragma once
// 主题一致的对话框。整个 app 用的是无边框深色壳（FramelessShell 自绘标题栏），
// 但直接用原生标题栏 exec 的对话框会和主窗口脱节，所以统一走 MDialog：
//   1) 新对话框可直接继承本类；
//   2) 已经建好布局的对话框（含 ladder 库内的触点/线圈/定时器等属性框）用
//      ApplyChrome() 补装同款标题栏，幂等；
//   3) Exec() 是统一的模态入口，替代散落的裸 dlg->exec()。
// ladder 库不依赖编辑器：它经 SetDialogChromeCallback 回调 ApplyChrome。
#include <QDialog>

class QLayout;

class MDialog : public QDialog
{
    Q_OBJECT
public:
    explicit MDialog(QWidget* parent = nullptr);

    // 给任意对话框装上与主窗口一致的自绘标题栏；重复调用无效果
    static void ApplyChrome(QDialog* dlg);
    // 统一模态入口：先装外观再 exec，返回 exec 的结果
    static int Exec(QDialog* dlg);
    // 兜底：给进程内**所有**顶层对话框自动补装标题栏。QMessageBox::warning 这类
    // 静态调用没有"构造后、exec 前"的插手点，只能等它自己的 Show 事件。
    // main() 里装一次即可；已手工装过的对话框有 _mdialogChromeDone 标记，不会重复。
    static void InstallAutoChrome();
    // 允许外部宿主禁用或将自动标题栏限定在指定根窗口子树内，防止污染宿主弹窗。
    static void SetChromeEnabled(bool enabled);
    static void SetAutoChromeScope(QWidget* root);

protected:
    // 派生类用这个挂内容，不要 new QVBoxLayout(this)（根布局已被标题栏占用）
    void setContentLayout(QLayout* content);
};
