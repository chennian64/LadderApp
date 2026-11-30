#pragma once
// 任务配置编辑（编辑 ProjectDoc::tasks —— IEC 61131-3 任务表：类型 / 周期 / 优先级 /
// 看门狗 + 任务内 PROGRAM 执行顺序）。
// 纯 UI：结果直接写回 TaskConfig 向量，编译/调度由 runtime 解释。
// 两种用法：
//   1) 弹窗（默认）：确定/取消，确定前校验任务名；
//   2) 中央页签（embedded=true）：无按钮框，编辑即时生效（changed 信号），
//      校验失败只在页内提示、不阻塞（落盘由调用方在保存/检查前统一拉取）。
#include <QDialog>
#include <QStringList>

#include "ladderapp/common/ProjectDoc.hpp"

class QLabel;
class QListWidget;
class QLineEdit;
class QSpinBox;
class QPushButton;

class TasksDialog : public QDialog
{
    Q_OBJECT
public:
    TasksDialog(const std::vector<ladderapp::TaskConfig>& initial,
                const std::vector<ladderapp::PouDoc>& pous, QWidget* parent = nullptr,
                bool embedded = false);

    std::vector<ladderapp::TaskConfig> Result() const;
    // 页签常驻时 POU 集合可能变化：只更新"可添加程序"清单，不动任务数据
    void SetPrograms(const std::vector<ladderapp::PouDoc>& pous);
    // 页签被外部数据重建（如打开新工程）：整体换数据
    void Reload(const std::vector<ladderapp::TaskConfig>& tasks);

signals:
    void changed();   // 任务数据被编辑（embedded 下调用方据此回写文档）

private slots:
    void onTaskSelected();
    void addTask();
    void removeTask();
    void commitDetail();      // 右侧表单 -> 当前任务
    void addPouToTask();      // 弹出可选 PROGRAM 菜单
    void removePouFromTask();
    void movePou(int delta);

private:
    void loadDetail();
    void rebuildTaskList(int selectRow);
    QString taskSummary(int idx) const;
    QStringList availablePrograms(const ladderapp::TaskConfig& t) const;
    // 类型下拉的当前项 -> 枚举 / 反向；以及"这个类型需要哪些输入框"的联动
    ladderapp::TaskType CurrentType() const;
    void ApplyTypeEnabled();
    bool Validate(QString* why) const;   // 任务名非空且唯一 + 事件任务必须有变量
    void notifyChanged();                // embedded：校验提示 + changed()

    std::vector<ladderapp::TaskConfig> m_tasks;
    QStringList m_programs;   // 全部 PROGRAM POU 名（LD 隐式主程序不在其中）
    int m_currentRow{-1};     // 表单当前装载的任务行（提交目标，避免选中新行时误写）
    bool m_loading{false};
    bool m_embedded{false};

    QListWidget* m_taskList{nullptr};
    QLineEdit* m_name{nullptr};
    class QComboBox* m_type{nullptr};
    QSpinBox* m_interval{nullptr};
    QSpinBox* m_priority{nullptr};
    QLineEdit* m_eventVar{nullptr};
    class QCheckBox* m_autoStart{nullptr};
    class QCheckBox* m_wdEnable{nullptr};
    QSpinBox* m_wdTime{nullptr};
    QSpinBox* m_wdSens{nullptr};
    QLabel* m_typeHint{nullptr};    // 类型的语义说明（换类型时跟着变）
    QListWidget* m_pouList{nullptr};
    QPushButton* m_addPouBtn{nullptr};
    QPushButton* m_removePouBtn{nullptr};
    QPushButton* m_upBtn{nullptr};
    QPushButton* m_downBtn{nullptr};
    QLabel* m_validHint{nullptr};   // embedded：页内校验/生效提示
};
