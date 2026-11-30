#pragma once
// 产品内 PLC 单元测试管理器（对齐 CODESYS Test Manager，盘点文档 §4.4）：
//   · 用户可为当前工程编写测试用例（初始输入赋值、扫描周期数、输出变量断言）；
//   · 复用进程内 RuntimeEngine（virtual I/O，不启网络驱动）确定性执行，
//     每个用例运行前自动冷复位（Reset(true)），保证用例之间零状态串扰；
//   · 支持测试套件 JSON 导入/导出，以及交互式结果面板（通过率、逐条断言实际值）。
#include <QDialog>
#include <QJsonObject>
#include <QString>
#include <QVector>

#include <functional>

#include "ladderapp/common/ProjectDoc.hpp"

class QLabel;
class QProgressBar;
class QPushButton;
class QTableWidget;

struct PlcTestAssign {
    QString var;
    QString value;
};

struct PlcTestExpect {
    QString var;
    QString op = QStringLiteral("==");   // == / != / < / <= / > / >= / ~=
    QString expected;
    double tolerance = 1e-4;             // 仅 ~= 时生效
};

struct PlcTestCase {
    QString name;
    QString description;
    bool enabled = true;
    int cycles = 1;                      // 1..10000 扫描周期
    QVector<PlcTestAssign> inputs;
    QVector<PlcTestExpect> expects;
};

struct PlcTestAssertionResult {
    QString var;
    QString op;
    QString expected;
    QString actual;
    bool passed = false;
    QString detail;
};

struct PlcTestCaseResult {
    QString name;
    bool skipped = false;
    bool passed = false;
    double elapsedMs = 0.0;
    QString message;
    QVector<PlcTestAssertionResult> assertions;
};

struct PlcTestSuiteReport {
    bool compileOk = true;
    QString compileError;
    int total = 0;
    int passed = 0;
    int failed = 0;
    int skipped = 0;
    double totalMs = 0.0;
    QVector<PlcTestCaseResult> results;
};

// JSON 序列化（套件级导入/导出）
QJsonObject PlcTestSuiteToJson(const QVector<PlcTestCase>& cases);
bool PlcTestSuiteFromJson(const QJsonObject& obj, QVector<PlcTestCase>& out,
                          QString* err = nullptr);

// 解析/格式化快捷文本（每行 "var = val" 或 "var == val"）
QVector<PlcTestAssign> ParsePlcTestInputsText(const QString& text);
QString FormatPlcTestInputsText(const QVector<PlcTestAssign>& inputs);
QVector<PlcTestExpect> ParsePlcTestExpectsText(const QString& text);
QString FormatPlcTestExpectsText(const QVector<PlcTestExpect>& expects);

// 逐用例进度回调：返回 false 表示请求取消后续用例（已跑结果保留）
using PlcTestProgressFn =
    std::function<bool(int done, int total, const PlcTestCaseResult& latest)>;

// 在隔离的 RuntimeEngine 实例中编译并执行整套用例
PlcTestSuiteReport RunPlcTestSuite(const ladderapp::ProjectDoc& doc,
                                   const QString& includeDir,
                                   const QVector<PlcTestCase>& cases,
                                   const PlcTestProgressFn& onProgress = {});

class PlcTestManagerDialog : public QDialog
{
    Q_OBJECT
public:
    using RunnerFn = std::function<PlcTestSuiteReport(const QVector<PlcTestCase>&)>;
    using ProgressRunnerFn = std::function<PlcTestSuiteReport(
        const QVector<PlcTestCase>&, const PlcTestProgressFn&)>;

    explicit PlcTestManagerDialog(const QVector<PlcTestCase>& initialCases,
                                  RunnerFn runner,
                                  QWidget* parent = nullptr);

    void SetProgressRunner(ProgressRunnerFn runner) { m_progressRunner = std::move(runner); }

    const QVector<PlcTestCase>& Cases() const { return m_cases; }
    const PlcTestSuiteReport& LastReport() const { return m_report; }

private:
    void rebuildCaseTable();
    void showCaseDetail(int row);
    void runAll();
    void addCase();
    void editCase();
    void removeCase();
    void importJson();
    void exportJson();
    void updateSummary();

    QVector<PlcTestCase> m_cases;
    PlcTestSuiteReport m_report;
    RunnerFn m_runner;
    ProgressRunnerFn m_progressRunner;
    bool m_running{false};
    bool m_cancelRequested{false};

    QLabel* m_summary{nullptr};
    QProgressBar* m_progress{nullptr};
    QTableWidget* m_caseTable{nullptr};
    QTableWidget* m_detailTable{nullptr};
    QPushButton* m_runAllBtn{nullptr};
    QPushButton* m_cancelBtn{nullptr};
    QPushButton* m_editBtn{nullptr};
    QPushButton* m_delBtn{nullptr};
};
