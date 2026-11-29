#pragma once
// 工程静态分析与代码度量（CODESYS Static Analysis 对齐项 §4.3）：
// 复用 BuildCrossIndex 与 ParseStDecls，无需完整编译即可检查全工程静态规范与代码规模：
//   · SA001 (Warning) 未使用全局变量（已排除可视化/报警/配方/Trace/事件任务绑定）
//   · SA002 (Warning) 未使用局部变量（VAR / VAR_TEMP，排除接口引脚 VAR_INPUT/OUTPUT/IN_OUT）
//   · SA003 (Warning) 空实现 POU
//   · SA004 (Warning) 未被任务调度的 PROGRAM（仅在存在任务表且无 CONFIGURATION 文本时）
//   · SA005 (Error)   任务引用不存在的 POU
//   · SA006 (Info)    过长文本 POU（非空代码行 > 300 行）
#include <QDialog>
#include <QString>
#include <QVector>
#include <functional>

class QComboBox;
class QLabel;
class QLineEdit;
class QTableWidget;
class VarScope;

namespace ladderapp {
struct ProjectDoc;
}

enum class StaticSeverity {
    Info = 0,
    Warning = 1,
    Error = 2,
};

struct StaticFinding {
    QString ruleId;
    StaticSeverity severity = StaticSeverity::Warning;
    QString scope;     // "全局" / "任务" / POU 名
    QString target;    // 变量名 / POU 名 / 任务名
    QString message;
};

struct StaticMetrics {
    int pouCount = 0;
    int stPouCount = 0;
    int ldPouCount = 0;
    int fbdPouCount = 0;
    int sfcPouCount = 0;
    int cfcPouCount = 0;
    int ilPouCount = 0;
    int globalVarCount = 0;
    int localVarCount = 0;
    int totalCodeLines = 0;
    int taskCount = 0;
    int alarmCount = 0;
    int visuPageCount = 0;
    int visuElementCount = 0;
};

struct StaticReport {
    StaticMetrics metrics;
    QVector<StaticFinding> findings;
};

StaticReport RunStaticAnalysis(const ladderapp::ProjectDoc& doc, const VarScope& scope);

class StaticAnalysisDialog : public QDialog
{
    Q_OBJECT
public:
    explicit StaticAnalysisDialog(const StaticReport& initial,
                                  std::function<StaticReport()> rerunFn = {},
                                  QWidget* parent = nullptr);

    void SetReport(const StaticReport& report);
    int VisibleFindingCount() const;

signals:
    void jumpToPou(const QString& pouName);

private:
    void applyFilter();
    void exportCsv();

    StaticReport m_report;
    std::function<StaticReport()> m_rerunFn;
    QLabel* m_metricsLabel{nullptr};
    QComboBox* m_severityFilter{nullptr};
    QLineEdit* m_search{nullptr};
    QTableWidget* m_table{nullptr};
};
