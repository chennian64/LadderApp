#pragma once
// 微分监视器（GX Works 的差分监视）：登记若干 BOOL 变量，运行期间按收到的
// 每一帧变量快照检测上升/下降沿并计数 —— "这个信号到底跳了多少次"不用再靠
// 人眼盯声明表。列与 GX 对齐：变量名 | 条件 | 任务 | 计数 | 状态 | 注释。
//
// 快照由宿主喂（三条运行通路都在 EditorWindow 汇合）：
//   · 在线引擎（EtherCatMonitor::varsUpdated，200ms 轮询）
//   · 指令测试面板（BasicInstrPanel::varsUpdated，LA1 上位机仿真）
//   · 本地调试会话（StDebugger 每个周期结束/断点暂停后的 Vars() 快照）
// 计数只在「启动」后累计，首帧只立基线（没有上一帧就没有"沿"可言），
// 「停止」冻结计数但不清零，「启动」清零重新来 —— 与 GX 的口径一致。
// 本地 LD 仿真（MainControl 内部循环）不回宿主快照，因此不计数。
//
// 登记行随工程保存（ProjectDoc::edgeMonitor；condition 存 "rise"/"fall"），
// 计数是运行期状态不落盘。添加对话框的变量候选与"任务"列由宿主按当前工程
// 现算（符号表随声明随时变，不缓存）。
#include <QWidget>

#include <functional>
#include <map>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

class EdgeMonitorPanel : public QWidget
{
    Q_OBJECT
public:
    explicit EdgeMonitorPanel(QWidget* parent = nullptr);

    // 变量候选（添加对话框的下拉）：名字 -> 注释。宿主在打开对话框时现取。
    using VariableProvider = std::function<std::map<QString, QString>()>;
    void SetVariableProvider(VariableProvider fn) { m_provider = std::move(fn); }
    // 变量挂在哪个任务下（添加行时解析一次；返回空 = 显示 "—"）
    using TaskResolver = std::function<QString(const QString& var)>;
    void SetTaskResolver(TaskResolver fn) { m_taskOf = std::move(fn); }

    // 顶栏 "应用名: xxx"（跟随工程开关，宿主在 updateTitleBar 里喂）
    void SetAppName(const QString& name);

    // 登记行与工程文件的往返
    std::vector<ladderapp::EdgeMonitorEntry> Entries() const;
    void LoadEntries(const std::vector<ladderapp::EdgeMonitorEntry>& entries);

    // 宿主喂一帧变量快照（名字 -> 整数值；非 0 即 TRUE）。未启动时只记账不
    // 计数；空帧（断开时的空广播）跳过，不冲掉已有基线。
    void FeedSnapshot(const std::map<std::string, long long>& numeric);

    // 启动/停止（顶栏按钮的同款动作，宿主/自动化探针可直接调）：
    // 启动 = 计数清零 + 基线作废；停止 = 冻结计数。
    void startMonitor();
    void stopMonitor();

    // 按名字（大小写不敏感）取当前计数；没有这一行返回 -1（冒烟/测试断言用）
    long long CountOf(const QString& name) const;

signals:
    // 登记行变化（添加/删除/改注释/换条件）—— 宿主据此置脏保存
    void entriesChanged();
    void monitorStarted();

private:
    void buildUi();
    void appendEntryDialog();
    void removeSelectedRows();
    void addRow(const QString& name, bool rise, const QString& comment,
                const QString& task);
    void setStatus(int row, const QString& text);
    QString conditionText(int row) const;
    // 添加对话框取候选（provider 为空/无工程时退化成空列表，仍可手输名字）
    std::map<QString, QString> candidates() const;

    struct Row {
        QString name;
        std::string lowerKey;   // 预缓存小写键，避免每帧整表重建小写映射（N13）
        bool rise = true;       // true=上升沿 false=下降沿
        QString comment;
    };
    QVector<Row> m_rows;
    // 运行态（与 m_rows 平行）：计数 + 边沿基线（首帧立基线，第二帧起才判沿）
    QVector<long long> m_counts;
    QVector<bool> m_hasPrev;
    QVector<bool> m_prev;
    bool m_running = false;
    bool m_loading = false;     // LoadEntries 期间不发 entriesChanged

    VariableProvider m_provider;
    TaskResolver m_taskOf;
    QLabel* m_appName{nullptr};
    QPushButton* m_start{nullptr};
    QPushButton* m_stop{nullptr};
    QTableWidget* m_table{nullptr};
};
