#pragma once
// SFC 运行期标志面板（CODESYS FlagDefinition 15 项里的 12 个已实现项）：
// 每行一个标志，值列随监控快照帧刷新（BOOL 读数值快照、STRING 读文本快照），
// 输入标志（SFCInit/SFCReset/SFCQuitError/SFCPause/SFCTip/SFCTipMode/
// SFCEnableLimit）带「置 1 / 清 0」按钮 —— CODESYS 在线态 SFC 工具条
// （初始化/复位/暂停/单步）的对等物。
//
// 槽名走 ieccore 的**一条**规则 SfcFlagTarget：工程声明表命中同名变量时，CODESYS 的
// 语义是"标志即变量"——机制读写的是那个工程变量（bound=true，用声明拼写）；没命中才是
// 内部槽 "$SFC_<pou>_F_<FLAG>"（SfcFlagVarName）。面板**不能自己拼 SfcFlagVarName**：
// 绑定时快照键是声明名，按内部槽去读永远是 "—"，按内部槽去写就是写一格不存在的变量
// （10-15 复核抓到的那条：面板注释曾经宣称"两条路都自然覆盖"，其实只覆盖了没绑定的那条）。
// 所以名字由宿主经 setSlotResolver 交进来，读值与写值共用同一个出口。
//
// 喂帧由宿主经既有快照通路调用（onMonitorVars / feedEdgeMonitorFromDebug，
// 与 SFC 画布点灯同一帧）；写值经 flagWriteRequested 信号交回宿主，由
// writeOrForceVar 统一走「在线引擎 / 设备 LA1 / 本地调试 / 画布仿真」四条
// 通路之一（画布置步同口径，面板不复算第二套分发）。
#include <QWidget>
#include <QSet>

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "ladderapp/iec/SfcFlags.hpp"

class QLabel;
class QPushButton;
class QTableWidget;
class QTableWidgetItem;

class SfcFlagPanel : public QWidget
{
    Q_OBJECT

public:
    explicit SfcFlagPanel(QWidget* parent = nullptr);

    // 一帧快照（名字 -> 数值 / 名字 -> 显示文本）。pouName 为空 = 当前页不是
    // SFC：12 行保留、值列全显 "—"（判据与手动翻页都不跳表）。键按 ASCII
    // 小写归一后查槽（与 onMonitorVars 里 _x_ 点灯同口径）。
    void FeedFrame(const QString& pouName,
                   const std::map<std::string, long long>& values,
                   const std::map<std::string, std::string>& text);

    // 宿主回显（写入被拒的原因 / 写入成功回执）。空串 = 清空。
    void ShowNote(const QString& text);

    // 本 POU 未启用的标志（\ref SfcChart::flags 的 Use=false；大小写不敏感）。
    // 未启用的行不读写槽：值列显示「未启用」、置/清按钮禁用。空集合 = 全部启用
    // （旧工程/未配置的同一口径）。宿主在喂帧前按当前 SFC 页下发。
    void SetUnusedFlags(const QSet<QString>& names);

    // 有效槽名解析器（宿主给，读值与写值共用它）。返回空串 = 解析失败（同名但类型
    // 不符），why 带人话原因。没装解析器时退回内部槽拼法（离线自检/单测构造面板
    // 时不该把值列全变成 "—"，那条路径本来也没有工程声明表可比）。
    void setSlotResolver(
        std::function<QString(const QString& pouName, ladderapp::SfcFlag, QString* why)> r);

    // 变量表变更或重新编译后由宿主调用：作废槽名缓存并立即重刷当前 POU 映射。
    void InvalidateSlots();

    // ---- 只读访问器（判据/测试用，替代按可见文本找控件）----
    int FlagCount() const;
    QString FlagNameAt(int row) const;    // CODESYS 拼写（"SFCInit"）
    QString FlagTypeAt(int row) const;    // "BOOL" / "STRING"
    bool FlagIsInputAt(int row) const;    // 输入标志才有置/清按钮
    QString ValueTextOf(const QString& flagName) const;   // 当前值列文本
    QString PouName() const { return m_pou; }
    QPushButton* SetButtonOf(const QString& flagName) const;
    QPushButton* ClearButtonOf(const QString& flagName) const;
    // 该行走的是哪个名字：bound 时是工程声明拼写，否则是内部槽。判据用它钉"绑定
    // 那一跳真的换了目标"（比按值列文本判更直接：值列空快照时也是 "—"）。
    QString SlotNameOf(const QString& flagName) const;

signals:
    // 输入按钮：宿主解析有效槽名（与面板读值同一个出口）并走 writeOrForceVar。
    // on=true 置 1、false 清 0（普通写值，不强压 —— 输入标志没有机制写入方，写一次即生效）。
    void flagWriteRequested(const QString& pouName, ladderapp::SfcFlag flag,
                            bool on);

private:
    void buildUi();
    static bool IsBool(ladderapp::SfcFlag f);
    static std::string LowerAscii(const std::string& s);
    int RowOf(const QString& flagName) const;   // -1 = 没有这一行
    // 当前 POU 的有效槽名表（POU 变了才重算一次；每帧重算要扫全工程声明表）
    void RefillSlots();
    void UpdateButtonStates();
    QString SlotOf(ladderapp::SfcFlag f) const;

    std::vector<ladderapp::SfcFlag> m_flags;    // SfcImplementedFlags() 原序
    QSet<QString> m_unused;                     // 未启用标志名（小写，见 SetUnusedFlags）
    QString m_pou;                              // 当前喂帧的 SFC POU 名
    std::function<QString(const QString&, ladderapp::SfcFlag, QString*)> m_slotResolver;
    QString m_slotPou;                          // m_slots 属于哪个 POU
    std::map<QString, QString> m_slots;         // 标志名 -> 有效槽名
    QString m_slotNote;                         // 解析失败时的人话原因（第一条）
    QLabel* m_pouLabel{nullptr};
    QLabel* m_noteLabel{nullptr};
    QTableWidget* m_table{nullptr};
    // 与行平行：值单元格 + 输入行按钮（只读行为 nullptr）
    std::vector<QTableWidgetItem*> m_cells;
    std::vector<QPushButton*> m_setBtns;
    std::vector<QPushButton*> m_clrBtns;
};
