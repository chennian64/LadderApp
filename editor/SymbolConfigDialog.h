#pragma once
// 符号配置：对外导出的符号清单（OPC UA 的 Vars 节点 / LA1 的 GetMap 节点表）。
//
// 清单本身刻意**不可手填**：符号集不是人工维护的名单，而是装载时按
// ladderapp::VisibleVarDecls(project) 推导出来的那份（全局变量 + 各 POU 声明表 +
// IO 位 + 轴状态 + LD 符号表）。手工维护第二份清单必然与装载口径漂移 —— 那正是
// "上位机能读到 A、PLC 里却是 B"这类问题的根。要增删符号就改声明（声明表 /
// EtherCAT 组态），这里立刻跟着变。
//
// 页内可改两件事：
//   1. **勾选哪些符号对外发布**（CODESYS 的"导出"列）。落盘是 symbols.exclude
//      （黑名单），语义是"取消勾选 = 从对外发布里去掉，但变量本身还在"：
//        · 程序可见性 / 编译 / 监视表 / 强制表 —— 不受影响
//        · LA1 GetVars（在线监视通道）—— 不受影响
//        · Modbus 地址表 —— 不受影响（地址按名排序连续编址，抽掉一个会让后面
//          全体前移，现场固化的寄存器地址就全错了）
//        · OPC UA 的 Vars 节点 / GetMap 的 opcua.nodes —— 生效（唯一作用面）
//      用黑名单而不是白名单：白名单会让"新声明的变量默认不导出"，而且 FB 实例
//      前缀、FBD 定时器状态槽这类派生名会静默从 OPC UA 消失。
//   2. **读写权限**（"访问"列，点击切换）：按类型 → 只读 → 读写 → 按类型。
//      落盘是 symbols.readOnly / symbols.readWrite；两个名单都不含 = 按类型
//      （字符串族只读，其余可读可写，与批 P 的行为一致）。
//
// 结构体/数组符号会**展开成子节点行**（缩进 + "└"）：子节点名就是 OPC UA 里
// 的 BrowseName，也是解释器里的平面槽名（"G_S.A" / "G_ARR[3].B"）。展开规则
// 与运行期建地址空间时用的是同一份（stengine/StTypeLeaves）—— 页面上看到的
// 子节点与实际发布的节点不许有两套答案。
#include <QDialog>
#include <string>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"
#include "ladderapp/st/StEngine.hpp"

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

class SymbolConfigDialog : public QDialog
{
    Q_OBJECT
public:
    // types 可空：只有运行时装载期才解析得出结构体/数组的成员表。为空时聚合
    // 符号只显示一行（不展开），并在 tooltip 里说明原因 —— 不假装它没有成员。
    explicit SymbolConfigDialog(const ladderapp::ProjectDoc& doc,
                               const ladderapp::StTypeTable* types = nullptr,
                               QWidget* parent = nullptr, bool embedded = false);

    // 按当前文档重画（声明表/组态变了要能刷新）。types 传空 = **清掉类型表**、
    // 不展开聚合符号 —— 保留上一次的表会让页面画出已经被改掉的成员。
    void Reload(const ladderapp::ProjectDoc& doc,
                const ladderapp::StTypeTable* types = nullptr);
    int SymbolCount() const { return m_count; }
    // 勾着"导出"的行数（按表算，不是"总数 - 名单长度"：名单里可能还留着
    // 已经不在声明表中的陈旧名字，那不该算进导出数）。子节点行没有勾选框，
    // 不参与计数（父符号勾着，子节点就发布）。
    int ExportedCount() const;

signals:
    // 页内"刷新"：本页不持有工程，由主窗口拿当前文档回灌（Reload）
    void reloadRequested();
    // 导出勾选或读写权限变了：三个名单一起回写。**不拆成两个信号**：两处各构造
    // 一份 cfg 的话，"先改权限再勾导出"会让后一次把前一次的结果抹掉。
    // 名单含本页看不见的陈旧条目，原样带回（不静默丢）。
    void symbolConfigChanged(const QStringList& exclude, const QStringList& readOnly,
                             const QStringList& readWrite);

private:
    void rebuild(const ladderapp::ProjectDoc& doc);
    void applyFilter();
    QString TableText() const;   // 制表符分隔的整表文本（复制用）
    void toggleExported(const QString& name, bool exported);
    void paintRowExportState(int row, bool exported);
    void paintAllExportStates();
    void cycleAccess(int row);
    void emitConfig();

    bool IsForcedReadOnly(const std::string& name) const;
    bool IsForcedReadWrite(const std::string& name) const;
    QString AccessText(const std::string& name, const std::string& type) const;

    QTableWidget* m_table{nullptr};
    QLineEdit* m_filter{nullptr};
    QLabel* m_stats{nullptr};
    QPushButton* m_selectAll{nullptr};
    int m_count{0};
    // 三个名单都原样保留大小写与陈旧条目：改一项只动一个名字
    std::vector<std::string> m_exclude;
    std::vector<std::string> m_readOnly;
    std::vector<std::string> m_readWrite;
    ladderapp::StTypeTable m_types;
    bool m_hasTypes{false};
    bool m_updating{false};   // 重建/批量操作期间抑制 itemChanged 回声
};
