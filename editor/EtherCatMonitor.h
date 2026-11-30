#pragma once
// EtherCAT 运行控制 + 轴/IO 状态：网卡枚举 / 模拟模式 -> 连接（加载当前工程、起
// 扫描线程）-> 运行/暂停/停止 / 在线修改，轴状态与 IO 位按 200ms 轮询刷新。
//
// **没有自己的变量监视表**：变量的运行值一律回各 POU 的声明表看（声明与监控是
// 同一个控件，见 VarTableWidget/PouDeclPane 的监控态），所以本类只留"控制 +
// 设备侧状态"。控制行由宿主取走放进状态栏，轴/IO 两张表由宿主按需弹窗查看。
//
// 纯 UI：引擎为 runtimecore 的 rt::RuntimeEngine（无 Qt），本类只做展示与控制；
// 轴/IO 状态经运行时注入的命名变量（AX*_ACT_POS、IO 位名等）由变量快照读出。
#include <QTimer>
#include <QWidget>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>

#include "ladderapp/common/ProjectDoc.hpp"

class QComboBox;
class QCheckBox;
class QDialog;
class QLabel;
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

    // 工程更新时同步（连接中不接受变更，返回 false；改动记为待下发，
    // 由 ApplyOnlineChange 走引擎的在线换入）
    bool SetProject(const ladderapp::ProjectDoc& doc, const QString& filePath);
    // 在线换入待下发的工程：编译在锁外（程序照常跑），换入在锁内（扫描冻结一个
    // 基周期）。返回 false 时 lastError 给出逐条原因（组态段改动只能停机重装）。
    bool ApplyOnlineChange();
    bool HasPendingChange() const { return m_hasPending; }
    const QString& LastError() const { return m_lastError; }
    // 使帧指纹缓存失效，强制下一次 poll 广播完整快照（切页/启动边沿监视/展开标志面板用）
    void InvalidateFrameCache() { m_hasFrameHash = false; }
    bool Connected() const { return m_engine != nullptr; }
    // 发起连接（连接失败弹错误框；供菜单/截图模式程序化调用），返回是否成功
    bool Connect();
    void Disconnect();

    // ---- 「在线」菜单的复位与仿真入口 ----
    // 复位是一次性动作、不是可停留的状态（语义见 RuntimeEngine.h 的 Reset 注释）：
    // 热复位回声明初值但保留 RETAIN，冷复位连 RETAIN 一起回（等同首次下载）。
    // 未连接时返回 false，why 给出可直接展示的原因。
    bool ResetRuntime(bool cold, QString* why = nullptr);
    // 初始值复位：先撤全部强制、再热复位。强制不撤的话初值立刻又被强制值盖掉，
    // 用户在表里看到的还是强制那一格，等于没复位。
    bool ResetInitialValues(QString* why = nullptr);
    // 仿真（模拟模式）：装载时就定了，连接中改不了 —— SetSimulating 会拒绝并说明
    bool Simulating() const;
    bool SetSimulating(bool on, QString* why = nullptr);
    // 立即重排各表并广播一次快照（C++/Qt 芯片与 LD 方块芯片都要重刷文本）
    void RefreshDisplay();

    // 运行控制行（网卡/刷新/模拟模式/连接/运行/暂停/停止/在线修改/状态）。
    // 由宿主 reparent 进状态栏 —— CODESYS 的运行控制就在状态栏，不占面板。
    QWidget* ControlBar() const { return m_ctrlBar; }

    // 轴状态 / IO 位 两张表：宿主按需弹窗查看（面板已取消，表还在）
    void ShowAxesDialog();
    void ShowIoDialog();

    // 声明表「值」列改值 -> 强制该变量（IEC 61131-5 force_variable：之后所有
    // 落到这一格的写入都被吞掉，直到 ReleaseForce）。
    // text 是用户在表格里敲的 IEC 字面量（FALSE / 2#1010 / 1.5 / 'abc'）。
    // 成功返回 true；失败时 why 给出可直接展示的原因（槽不存在、形态不符…）。
    bool ForceVarText(const QString& name, const QString& text, QString* why);
    // 写入值（一次性，CODESYS 的"写入值"）：只改这一格一次，下一拍的程序赋值或
    // 周期头输入注入就把它覆盖。**不是强制** —— 不进强制表、不带 F 标记。
    // 走 RuntimeEngine::SetValues（按声明类型分流），被强制的格子仍会被吞掉
    //（要改值得先撤强制，CODESYS 同口径）。
    bool WriteVarText(const QString& name, const QString& text, QString* why);
    // 撤除某个变量的强制（撤除后由下一拍的注入/程序执行自然带回原值）
    bool ReleaseForce(const QString& name);
    // 强制表回读（名字 -> 值文本）：画布据此给被强制的值画 F 标记
    std::map<std::string, std::string> ForceTexts();
    // 释放全部强制（调试菜单「释放值」/ 画布 Alt+F7）。返回撤掉的条数。
    std::size_t ReleaseAllForces();

    // 在线动作（连接/应用改动）前由宿主注入的同步收口：把编辑器内容同步进
    // 文档并保证 LD 的 IR 是新的。forConnect=true 时宿主还需保证磁盘文件是
    // 新的（连接下载的是文件）；返回 false 表示用户取消或编译失败，动作中止。
    void SetOnlineSyncHook(std::function<bool(bool forConnect)> hook)
    {
        m_syncHook = std::move(hook);
    }

signals:
    void connectionChanged(bool up);
    // 用户在右键菜单里换了显示进制（CODESYS"显示模式"）：宿主主窗口据此重排
    // 调试监视表/LD 芯片等其余面，本类的表由自己刷
    void displayRadixChanged(int radix);
    // 在线修改换入成功（给消息面板一句可回溯的摘要：分段耗时决定扫描被冻了多久）
    void onlineChanged(const QString& info);
    // 每次轮询广播变量快照（断开时发空表）；LD/ST 编辑器与**各 POU 声明表**
    // 据此显示实时值/值芯片。
    // 同线程直连，std::map 无需注册元类型
    // 在线快照广播给 LD/ST 编辑器的运行值芯片与声明表的监控态：numeric 供
    // LD 方块（其存储本就是位/整数），text 供 ST 内联芯片与声明表「值」列
    // （REAL 要带小数、STRING/WSTRING 要带引号，只有整数视图会把它们显示成 0）。
    // 两者来自同一帧快照。
    void varsUpdated(const std::map<std::string, long long>& numeric,
                     const std::map<std::string, std::string>& text);

private slots:
    void refreshAdapters();
    void doConnect();
    void doDisconnect();
    void poll();

private:
    void buildUi();
    void buildControlBar(QWidget* host);
    void rebuildTables();   // 依工程重建轴/IO 行（连接与断开状态均可调用）
    void updateControls();
    // 右键"显示模式"：切进程进制、刷自己两张表并广播给宿主主窗口
    void showRadixMenu(const QPoint& pos, QWidget* host);
    // 把某张表装进一个非模态弹窗（表是本类的实例，弹窗只借用，不随弹窗销毁）
    void showTableDialog(QDialog*& dlg, QTableWidget* table,
                         const QString& title, int w, int h);

    ladderapp::ProjectDoc m_doc;
    // 连接中收到的工程更新先存这里：装载中的组态/映像不能就地改，等用户点
    // "应用工程改动"才编译并换入（避免每次同步都跑一遍装载流程）
    ladderapp::ProjectDoc m_pendingDoc;
    std::function<bool(bool forConnect)> m_syncHook;
    bool m_hasPending{false};
    QString m_lastError;
    QString m_filePath;
    std::unique_ptr<ladderapp::rt::RuntimeEngine> m_engine;

    QWidget* m_ctrlBar{nullptr};       // 运行控制行（被宿主放进状态栏）
    QComboBox* m_adapter{nullptr};
    QCheckBox* m_fake{nullptr};
    QPushButton* m_refreshBtn{nullptr};
    QPushButton* m_connectBtn{nullptr};
    QPushButton* m_runBtn{nullptr};
    QPushButton* m_pauseBtn{nullptr};
    QPushButton* m_stopBtn{nullptr};
    QPushButton* m_applyBtn{nullptr};
    QLabel* m_state{nullptr};
    QTableWidget* m_axes{nullptr};
    QTableWidget* m_io{nullptr};
    QDialog* m_axesDlg{nullptr};        // 借用 m_axes 的弹窗（关掉不销毁表）
    QDialog* m_ioDlg{nullptr};
    QTimer m_pollTimer;
    // 监视帧内容指纹：值逐字未变的稳态不广播（消费者要按页签数 × 变量数摊钱）。
    // 断开/重连/换工程时复位 —— 重连后的第一帧必须发，哪怕值恰好与上轮相同。
    std::uint64_t m_frameHash{0};
    bool m_hasFrameHash{false};
    // 变量值文本缓存（N5）：按 (kind, i, d, s, type, radix) 复用上次 FormatIecValueText 结果，
    // 稳态 200ms 轮询避免对未变化变量重复格式化
    struct FmtCacheEntry {
        int kind{0};
        long long i{0};
        double d{0.0};
        std::string s;
        std::string type;
        int radix{10};
        std::string text;
    };
    std::map<std::string, FmtCacheEntry> m_fmtCache;
};
