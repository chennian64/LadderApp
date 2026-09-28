#pragma once
// 无边框窗口壳：自绘标题栏（图标/标题/最小化/最大化/关闭）+ QWK::WidgetWindowAgent
// 窗口代理（third_party/qwindowkit，参考官方 examples/mainwindow 的 in-place 模式）。
//   主窗口：FramelessShell::InstallMainWindow(this) —— 标题栏经 setMenuWidget 置顶，
//           原菜单栏内嵌进标题栏左侧。
//   对话框：FramelessShell::InstallDialog(this) 返回标题栏（仅关闭按钮），
//           由调用者插到布局第 0 行。
#include <QWidget>

class QLabel;
class QPushButton;
class QMenuBar;
class QMainWindow;
class QDialog;

class FramelessTitleBar : public QWidget
{
    Q_OBJECT
public:
    // windowButtons=false 时只保留关闭按钮（模态配置对话框用）
    explicit FramelessTitleBar(QWidget* window, bool windowButtons = true);

    // 主窗口：把 QMenuBar 内嵌到标题栏左侧（并豁免菜单区域的拖拽命中测试）
    void embedMenuBar(QMenuBar* menuBar);

    // 系统按钮访问器（FramelessShell 安装 agent 时注册用）
    QPushButton* iconButton() const { return m_iconBtn; }
    QPushButton* minimizeButton() const { return m_minBtn; }
    QPushButton* maximizeButton() const { return m_maxBtn; }
    QPushButton* closeButton() const { return m_closeBtn; }

signals:
    // 标题栏图标被点击（主窗口接"关于"；否则图标点击没有任何反馈）
    void iconClicked();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    void refreshMaxIcon();
    void refreshIcons();   // 按当前主题换深/浅色描边图标（浅色主题用 *_d.svg）

    QWidget* m_win{nullptr};      // 宿主窗口（拖拽目标）
    QLabel* m_title{nullptr};
    QPushButton* m_iconBtn{nullptr};
    QPushButton* m_minBtn{nullptr};
    QPushButton* m_maxBtn{nullptr};
    QPushButton* m_closeBtn{nullptr};
};

namespace FramelessShell {

// 主窗口接入：构建标题栏 + agent，setMenuWidget 置顶并内嵌 menuBar；返回标题栏。
// menuBar 必须是外部新建的 QMenuBar（不能用 QMainWindow::menuBar()——
// setMenuWidget 会把旧 menuWidget deleteLater，导致 hitTest 注册悬空、菜单点击失效）。
FramelessTitleBar* InstallMainWindow(QMainWindow* w, QMenuBar* menuBar);

// 对话框接入：构建标题栏（仅关闭按钮）+ agent；返回标题栏，调用者插入布局第 0 行。
FramelessTitleBar* InstallDialog(QDialog* w);

} // namespace FramelessShell
