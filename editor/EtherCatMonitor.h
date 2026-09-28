#pragma once
// EtherCAT 在线监控页（停靠面板）：网卡枚举 / 模拟模式 -> 连接（加载当前工程、
// 起扫描线程）-> 轴状态 / IO 位 / 变量表 200ms 轮询刷新；模拟模式支持强制输入位。
// 纯 UI：引擎为 runtimecore 的 rt::RuntimeEngine（无 Qt），本类只做展示与控制；
// 轴/IO 状态经运行时注入的命名变量（AX*_ACT_POS、IO 位名等）由变量快照读出。
#include <QTimer>
#include <QWidget>
#include <map>
#include <memory>

#include "ladderapp/common/ProjectDoc.hpp"

class QComboBox;
class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

namespace ladderapp {
namespace rt {
class RuntimeEngine;
}
}  // namespace ladderapp

class EtherCatMonitor : public QWidget
{
    Q_OBJECT
public:
    explicit EtherCatMonitor(QWidget* parent = nullptr);
    ~EtherCatMonitor() override;

    // 工程更新时同步（连接中不接受变更，返回 false）
    bool SetProject(const ladderapp::ProjectDoc& doc, const QString& filePath);
    bool Connected() const { return m_engine != nullptr; }
    // 发起连接（连接失败弹错误框；供菜单/截图模式程序化调用），返回是否成功
    bool Connect();
    void Disconnect();

signals:
    void connectionChanged(bool up);
    // 每次轮询广播变量快照（断开时发空表）；LD/ST 编辑器据此显示实时值芯片。
    // 同线程直连，std::map 无需注册元类型
    // 在线快照广播给 LD/ST 编辑器的运行值芯片：numeric 供 LD 方块（其存储本就是
    // 位/整数），text 供 ST 内联芯片（REAL 要带小数、STRING/WSTRING 要带引号，
    // 只有整数视图会把它们显示成 0）。两者来自同一帧快照。
    void varsUpdated(const std::map<std::string, long long>& numeric,
                     const std::map<std::string, std::string>& text);

private slots:
    void refreshAdapters();
    void doConnect();
    void doDisconnect();
    void poll();

private:
    void buildUi();
    void rebuildTables();   // 依工程重建轴/IO 行（连接与断开状态均可调用）
    void updateControls();

    ladderapp::ProjectDoc m_doc;
    QString m_filePath;
    std::unique_ptr<ladderapp::rt::RuntimeEngine> m_engine;

    QComboBox* m_adapter{nullptr};
    QCheckBox* m_fake{nullptr};
    QPushButton* m_refreshBtn{nullptr};
    QPushButton* m_connectBtn{nullptr};
    QPushButton* m_runBtn{nullptr};
    QPushButton* m_pauseBtn{nullptr};
    QPushButton* m_stopBtn{nullptr};
    QLabel* m_state{nullptr};
    QTableWidget* m_axes{nullptr};
    QTableWidget* m_io{nullptr};
    QTableWidget* m_vars{nullptr};
    QLineEdit* m_varFilter{nullptr};
    QTimer m_pollTimer;
};
