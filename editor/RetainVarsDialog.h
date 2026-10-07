#pragma once
// 掉电保持变量（RETAIN / PERSISTENT）：把工程里带保持属性的变量集中成一张表。
//
// 为什么需要它：RETAIN/PERSISTENT 的语义在运行期是真落地的（独立介质、冷复位/下载
// 不清、只有"清除保持数据"才清），但原来只能在每个 POU 的声明表里逐行勾"保持"，
// PERSISTENT 更是只能手写 ST。这一页是唯一的"保持变量总览 + 编辑"入口：
//   · 全局变量 + 各 POU 变量一起列，勾选直接回写 VarDecl::retain / persistent；
//   · 顶部给出数量与字节估算、掉电保持区容量，便于判断装不装得下；
//   · 设备侧"清除保持数据"（LA1 服务 0x0084）从这里发起。
//
// 只改 retain/persistent 两个标记，其余字段（类型/地址/初值/注释）原样不动；
// 回写按"POU 名 + 变量名"匹配，不按下标 —— 页签常驻期间声明表可能被增删重排。
#include <QDialog>
#include <QString>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"

class QComboBox;
class QLabel;
class QPushButton;
class QTableWidget;
class HintLabel;   // 可缩的提示行（统计行很长，不能顶高本页最小宽度）

class RetainVarsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit RetainVarsDialog(const ladderapp::ProjectDoc& doc,
                              QWidget* parent = nullptr, bool embedded = false);

    // 页内勾选 -> 文档（只动 retain/persistent；找不到的变量跳过）
    void ApplyTo(ladderapp::ProjectDoc& doc) const;
    // 带保持属性的变量个数（树节点计数）
    int RetainedCount() const;
    // 按当前文档重画（页签常驻时声明表变了要能刷新）
    void Reload(const ladderapp::ProjectDoc& doc);

signals:
    void changed();          // 勾选/批量操作后（页签模式：调用方据此回写文档）
    void clearRequested();   // 点击"清除设备保持数据…"（由主窗口转设备管理器）

private:
    struct Row {
        bool global = false;         // true = 全局变量
        QString pou;                 // POU 名（global=false 时有效）
        QString name;
        QString type;
        QString address;
        bool retain = false;
        bool persistent = false;
    };

    void rebuild(const ladderapp::ProjectDoc& doc);
    void applyFilter();
    void refreshStats();
    void setCheckedRows(int column, bool on);   // 批量：-1 = 清除两列
    std::vector<int> visibleRows() const;       // 当前没被过滤掉的行号

    std::vector<Row> m_rows;
    // 用户在页内动过的行（下标同 m_rows）。ApplyTo 只写这些行：本页是从文档取的
    // 快照，整份回写会把"用户在声明表里刚勾的保持"按旧快照改回去。
    std::vector<char> m_touched;
    bool m_embedded{false};
    bool m_loading{false};

    QTableWidget* m_table{nullptr};
    QComboBox* m_filter{nullptr};
    HintLabel* m_stats{nullptr};
    QLabel* m_hint{nullptr};
    long long m_retainCap{8192};
};
