#pragma once
// 符号配置：对外导出的符号清单（OPC UA 的 Vars 节点 / LA1 的 GetMap 地址表）。
//
// 这一页刻意**只读**：符号集不是手填的名单，而是运行期装载时按
// ladderapp::VisibleVarDecls(project) 推导出来的那份（全局变量 + 各 POU 声明表 +
// IO 位 + 轴状态 + LD 符号表）。手工维护第二份清单必然与装载口径漂移 —— 那正是
// "上位机能读到 A、PLC 里却是 B"这类问题的根。要增删符号就改声明（声明表 /
// EtherCAT 组态），这里立刻跟着变。
//
// 因此本页的职责是：让用户看清"到底有哪些符号被导出去了、它们是什么类型、
// 从哪来、地址是什么、能不能写"，并能一键复制成清单去核对上位机侧。
#include <QDialog>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"

class QLabel;
class QLineEdit;
class QTableWidget;

class SymbolConfigDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SymbolConfigDialog(const ladderapp::ProjectDoc& doc,
                                QWidget* parent = nullptr, bool embedded = false);

    // 按当前文档重画（声明表/组态变了要能刷新）
    void Reload(const ladderapp::ProjectDoc& doc);
    int SymbolCount() const { return m_count; }

signals:
    // 页内"刷新"：本页不持有工程，由主窗口拿当前文档回灌（Reload）
    void reloadRequested();

private:
    void rebuild(const ladderapp::ProjectDoc& doc);
    void applyFilter();
    QString TableText() const;   // 制表符分隔的整表文本（复制用）

    QTableWidget* m_table{nullptr};
    QLineEdit* m_filter{nullptr};
    QLabel* m_stats{nullptr};
    int m_count{0};
};
