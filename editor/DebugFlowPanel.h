#pragma once
// 独立调试流程控制面板（对齐 CODESYS 调试流程控制面板，盘点文档 §3.6 ④）：
//   · 直接复用 EditorWindow 的权威 QAction（启动/继续/单周期/单行步进/运行到光标/停止、
//     切换断点/禁用断点/写入值/强制值），零状态分叉；
//   · 独立展示当前调试运行态徽章、周期计数、暂停位置与断点数量，支持在视图菜单自由开关与停靠。
#include <QString>
#include <QWidget>

class QAction;
class QLabel;

struct DebugFlowActions {
    QAction* start{nullptr};
    QAction* cont{nullptr};
    QAction* stepCycle{nullptr};
    QAction* stepLine{nullptr};
    QAction* runToCursor{nullptr};
    QAction* stop{nullptr};
    QAction* bpToggle{nullptr};
    QAction* bpDisable{nullptr};
    QAction* writeVal{nullptr};
    QAction* forceVal{nullptr};
};

struct DebugFlowState {
    bool active = false;
    bool remote = false;
    bool paused = false;
    bool nativeBlocked = false;
    long long cycle = 0;
    QString location;
    int bpCount = 0;
};

class DebugFlowPanel : public QWidget
{
    Q_OBJECT
public:
    explicit DebugFlowPanel(const DebugFlowActions& actions, QWidget* parent = nullptr);

    void UpdateState(const DebugFlowState& st);

private:
    QLabel* m_stateBadge{nullptr};
    QLabel* m_locationLabel{nullptr};
    QLabel* m_bpCountLabel{nullptr};
};
