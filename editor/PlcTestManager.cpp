#include "PlcTestManager.h"

#include "RuntimeEngine.h"

#include <QApplication>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QTemporaryFile>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace {

bool ParseNumericOrBool(const QString& text, double& out)
{
    const QString t = text.trimmed();
    if (t.compare(QStringLiteral("TRUE"), Qt::CaseInsensitive) == 0) {
        out = 1.0;
        return true;
    }
    if (t.compare(QStringLiteral("FALSE"), Qt::CaseInsensitive) == 0) {
        out = 0.0;
        return true;
    }
    bool ok = false;
    const double d = t.toDouble(&ok);
    if (ok) {
        out = d;
        return true;
    }
    return false;
}

QString FormatIrValue(const ladderapp::IrValue& v, const std::string& declType)
{
    if (v.IsStr()) return QString::fromStdString(v.s);
    if (v.IsReal()) return QString::number(v.d, 'g', 10);
    if (declType == "BOOL") {
        return v.i != 0 ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
    }
    return QString::number(v.i);
}

bool EvaluateExpect(const PlcTestExpect& ex,
                    const ladderapp::IrValue& actual,
                    const std::string& declType,
                    PlcTestAssertionResult& out)
{
    out.var = ex.var;
    out.op = ex.op.isEmpty() ? QStringLiteral("==") : ex.op;
    out.expected = ex.expected;
    out.actual = FormatIrValue(actual, declType);

    if (actual.IsStr()) {
        const QString act = QString::fromStdString(actual.s);
        if (out.op == QStringLiteral("==")) {
            out.passed = (act == ex.expected);
        } else if (out.op == QStringLiteral("!=")) {
            out.passed = (act != ex.expected);
        } else {
            out.passed = false;
            out.detail = QStringLiteral("字符串变量仅支持 == / !=");
            return false;
        }
        if (!out.passed) {
            out.detail = QStringLiteral("期望 %1 \"%2\"，实际 \"%3\"")
                             .arg(out.op, ex.expected, act);
        }
        return out.passed;
    }

    double expNum = 0.0;
    if (!ParseNumericOrBool(ex.expected, expNum)) {
        out.passed = false;
        out.detail = QStringLiteral("期望值无法解析为数值/布尔: %1").arg(ex.expected);
        return false;
    }
    const double actNum = actual.IsReal() ? actual.d : static_cast<double>(actual.i);
    if (out.op == QStringLiteral("==")) {
        out.passed = actual.IsReal()
                         ? (std::fabs(actNum - expNum) <= 1e-6)
                         : (actual.i == static_cast<long long>(std::llround(expNum)));
    } else if (out.op == QStringLiteral("!=")) {
        out.passed = actual.IsReal()
                         ? (std::fabs(actNum - expNum) > 1e-6)
                         : (actual.i != static_cast<long long>(std::llround(expNum)));
    } else if (out.op == QStringLiteral("~=")) {
        out.passed = std::fabs(actNum - expNum) <= std::max(0.0, ex.tolerance);
    } else if (out.op == QStringLiteral("<")) {
        out.passed = actNum < expNum;
    } else if (out.op == QStringLiteral("<=")) {
        out.passed = actNum <= expNum;
    } else if (out.op == QStringLiteral(">")) {
        out.passed = actNum > expNum;
    } else if (out.op == QStringLiteral(">=")) {
        out.passed = actNum >= expNum;
    } else {
        out.passed = false;
        out.detail = QStringLiteral("未知比较运算符: %1").arg(out.op);
        return false;
    }
    if (!out.passed) {
        out.detail = QStringLiteral("期望 %1 %2，实际 %3")
                         .arg(out.op, ex.expected, out.actual);
    }
    return out.passed;
}

class PlcTestCaseEditorDialog : public QDialog
{
public:
    explicit PlcTestCaseEditorDialog(const PlcTestCase& initial, QWidget* parent)
        : QDialog(parent)
    {
        setWindowTitle(initial.name.isEmpty() ? tr("新增 PLC 测试用例")
                                              : tr("编辑 PLC 测试用例"));
        resize(540, 440);
        auto* root = new QVBoxLayout(this);
        auto* form = new QFormLayout;

        m_name = new QLineEdit(initial.name, this);
        m_name->setPlaceholderText(tr("例如: MotorStart_Normal"));
        m_desc = new QLineEdit(initial.description, this);
        m_enabled = new QCheckBox(tr("启用该用例"), this);
        m_enabled->setChecked(initial.enabled);
        m_cycles = new QSpinBox(this);
        m_cycles->setRange(1, 10000);
        m_cycles->setValue(std::clamp(initial.cycles, 1, 10000));
        m_cycles->setSuffix(tr(" 周期"));

        m_inputs = new QPlainTextEdit(this);
        m_inputs->setPlaceholderText(tr("每行一条输入赋值，例如:\nstartBtn = TRUE\nsetpoint = 100"));
        m_inputs->setPlainText(FormatPlcTestInputsText(initial.inputs));

        m_expects = new QPlainTextEdit(this);
        m_expects->setPlaceholderText(
            tr("每行一条期望断言（支持 == != < <= > >= ~=），例如:\nmotorOut == TRUE\ncount >= 1"));
        m_expects->setPlainText(FormatPlcTestExpectsText(initial.expects));

        form->addRow(tr("用例名称:"), m_name);
        form->addRow(tr("说明:"), m_desc);
        form->addRow(QString(), m_enabled);
        form->addRow(tr("执行周期数:"), m_cycles);
        form->addRow(tr("输入赋值:"), m_inputs);
        form->addRow(tr("期望断言:"), m_expects);
        root->addLayout(form, 1);

        auto* btns = new QDialogButtonBox(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        connect(btns, &QDialogButtonBox::accepted, this, [this] {
            if (m_name->text().trimmed().isEmpty()) {
                QMessageBox::warning(this, windowTitle(), tr("用例名称不能为空。"));
                return;
            }
            accept();
        });
        connect(btns, &QDialogButtonBox::rejected, this, &QDialog::reject);
        root->addWidget(btns);
    }

    PlcTestCase Result() const
    {
        PlcTestCase tc;
        tc.name = m_name->text().trimmed();
        tc.description = m_desc->text().trimmed();
        tc.enabled = m_enabled->isChecked();
        tc.cycles = m_cycles->value();
        tc.inputs = ParsePlcTestInputsText(m_inputs->toPlainText());
        tc.expects = ParsePlcTestExpectsText(m_expects->toPlainText());
        return tc;
    }

private:
    QLineEdit* m_name{nullptr};
    QLineEdit* m_desc{nullptr};
    QCheckBox* m_enabled{nullptr};
    QSpinBox* m_cycles{nullptr};
    QPlainTextEdit* m_inputs{nullptr};
    QPlainTextEdit* m_expects{nullptr};
};

} // namespace

QJsonObject PlcTestSuiteToJson(const QVector<PlcTestCase>& cases)
{
    QJsonArray arr;
    for (const auto& tc : cases) {
        QJsonArray inArr;
        for (const auto& in : tc.inputs) {
            inArr.append(QJsonObject{
                {QStringLiteral("var"), in.var},
                {QStringLiteral("value"), in.value},
            });
        }
        QJsonArray exArr;
        for (const auto& ex : tc.expects) {
            exArr.append(QJsonObject{
                {QStringLiteral("var"), ex.var},
                {QStringLiteral("op"), ex.op},
                {QStringLiteral("expected"), ex.expected},
                {QStringLiteral("tolerance"), ex.tolerance},
            });
        }
        arr.append(QJsonObject{
            {QStringLiteral("name"), tc.name},
            {QStringLiteral("description"), tc.description},
            {QStringLiteral("enabled"), tc.enabled},
            {QStringLiteral("cycles"), tc.cycles},
            {QStringLiteral("inputs"), inArr},
            {QStringLiteral("expects"), exArr},
        });
    }
    return QJsonObject{
        {QStringLiteral("version"), 1},
        {QStringLiteral("cases"), arr},
    };
}

bool PlcTestSuiteFromJson(const QJsonObject& obj, QVector<PlcTestCase>& out,
                          QString* err)
{
    if (!obj.contains(QStringLiteral("cases")) || !obj.value(QStringLiteral("cases")).isArray()) {
        if (err != nullptr) *err = QStringLiteral("测试套件 JSON 缺少 cases 数组");
        return false;
    }
    QVector<PlcTestCase> parsed;
    const QJsonArray arr = obj.value(QStringLiteral("cases")).toArray();
    for (const auto& v : arr) {
        const QJsonObject o = v.toObject();
        PlcTestCase tc;
        tc.name = o.value(QStringLiteral("name")).toString().trimmed();
        if (tc.name.isEmpty()) continue;
        tc.description = o.value(QStringLiteral("description")).toString();
        tc.enabled = o.value(QStringLiteral("enabled")).toBool(true);
        tc.cycles = std::clamp(o.value(QStringLiteral("cycles")).toInt(1), 1, 10000);
        for (const auto& iv : o.value(QStringLiteral("inputs")).toArray()) {
            const QJsonObject io = iv.toObject();
            const QString vn = io.value(QStringLiteral("var")).toString().trimmed();
            if (!vn.isEmpty()) {
                tc.inputs.push_back({vn, io.value(QStringLiteral("value")).toString()});
            }
        }
        for (const auto& ev : o.value(QStringLiteral("expects")).toArray()) {
            const QJsonObject eo = ev.toObject();
            const QString vn = eo.value(QStringLiteral("var")).toString().trimmed();
            if (!vn.isEmpty()) {
                PlcTestExpect ex;
                ex.var = vn;
                ex.op = eo.value(QStringLiteral("op")).toString(QStringLiteral("=="));
                ex.expected = eo.value(QStringLiteral("expected")).toString();
                ex.tolerance = eo.value(QStringLiteral("tolerance")).toDouble(1e-4);
                tc.expects.push_back(ex);
            }
        }
        parsed.push_back(std::move(tc));
    }
    out = std::move(parsed);
    return true;
}

QVector<PlcTestAssign> ParsePlcTestInputsText(const QString& text)
{
    QVector<PlcTestAssign> out;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')) ||
            line.startsWith(QStringLiteral("//"))) {
            continue;
        }
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq <= 0) continue;
        const QString var = line.left(eq).trimmed();
        const QString val = line.mid(eq + 1).trimmed();
        if (!var.isEmpty()) out.push_back({var, val});
    }
    return out;
}

QString FormatPlcTestInputsText(const QVector<PlcTestAssign>& inputs)
{
    QStringList lines;
    for (const auto& in : inputs) {
        lines.append(QStringLiteral("%1 = %2").arg(in.var, in.value));
    }
    return lines.join(QLatin1Char('\n'));
}

QVector<PlcTestExpect> ParsePlcTestExpectsText(const QString& text)
{
    static const QStringList kOps = {
        QStringLiteral("=="), QStringLiteral("!="), QStringLiteral("<="),
        QStringLiteral(">="), QStringLiteral("~="), QStringLiteral("<"),
        QStringLiteral(">"),
    };
    QVector<PlcTestExpect> out;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')) ||
            line.startsWith(QStringLiteral("//"))) {
            continue;
        }
        QString matchedOp;
        int pos = -1;
        for (const QString& op : kOps) {
            pos = line.indexOf(op);
            if (pos > 0) {
                matchedOp = op;
                break;
            }
        }
        if (pos <= 0) continue;
        PlcTestExpect ex;
        ex.var = line.left(pos).trimmed();
        ex.op = matchedOp;
        ex.expected = line.mid(pos + matchedOp.size()).trimmed();
        if (!ex.var.isEmpty()) out.push_back(ex);
    }
    return out;
}

QString FormatPlcTestExpectsText(const QVector<PlcTestExpect>& expects)
{
    QStringList lines;
    for (const auto& ex : expects) {
        lines.append(QStringLiteral("%1 %2 %3").arg(ex.var, ex.op, ex.expected));
    }
    return lines.join(QLatin1Char('\n'));
}

PlcTestSuiteReport RunPlcTestSuite(const ladderapp::ProjectDoc& doc,
                                   const QString& includeDir,
                                   const QVector<PlcTestCase>& cases,
                                   const PlcTestProgressFn& onProgress)
{
    PlcTestSuiteReport report;
    report.total = cases.size();
    QElapsedTimer suiteTimer;
    suiteTimer.start();

    QTemporaryFile tmp(QDir::tempPath() + QStringLiteral("/ladderapp_unittest_XXXXXX.ldproj"));
    tmp.setAutoRemove(true);
    if (!tmp.open()) {
        report.compileOk = false;
        report.compileError = QStringLiteral("无法创建临时工程文件");
        return report;
    }
    std::string saveErr;
    const std::string text = doc.SaveToString(&saveErr);
    if (text.empty() && !saveErr.empty()) {
        report.compileOk = false;
        report.compileError = QString::fromStdString(saveErr);
        return report;
    }
    tmp.write(text.data(), static_cast<qint64>(text.size()));
    tmp.flush();
    const std::string tmpPath = tmp.fileName().toStdString();
    tmp.close();

    ladderapp::rt::RuntimeEngine engine;
    engine.SetIoMode("virtual");
    const int rc = engine.LoadAndCompile(tmpPath, includeDir.toStdString(),
                                         /*skipNetwork=*/true);
    if (rc != 0) {
        report.compileOk = false;
        QStringList logs;
        for (const auto& l : engine.RecentLog(15)) {
            logs.append(QString::fromStdString(l));
        }
        report.compileError =
            QStringLiteral("工程编译/装载失败（返回码 %1）").arg(rc) +
            (logs.isEmpty() ? QString() : QStringLiteral("\n") + logs.join(QLatin1Char('\n')));
        for (const auto& tc : cases) {
            PlcTestCaseResult cr;
            cr.name = tc.name;
            cr.skipped = !tc.enabled;
            cr.passed = false;
            cr.message = cr.skipped ? QStringLiteral("已禁用") : report.compileError;
            if (cr.skipped) ++report.skipped;
            else ++report.failed;
            report.results.push_back(std::move(cr));
        }
        report.totalMs = static_cast<double>(suiteTimer.nsecsElapsed()) / 1e6;
        return report;
    }

    const auto& varTypes = engine.VarTypes();

    int caseIdx = 0;
    for (const auto& tc : cases) {
        ++caseIdx;
        PlcTestCaseResult cr;
        cr.name = tc.name;
        if (!tc.enabled) {
            cr.skipped = true;
            cr.message = QStringLiteral("已禁用");
            ++report.skipped;
            report.results.push_back(cr);
            if (onProgress && !onProgress(caseIdx, cases.size(), cr)) break;
            continue;
        }

        QElapsedTimer caseTimer;
        caseTimer.start();
        engine.Reset(/*cold=*/true);

        bool inputOk = true;
        if (!tc.inputs.isEmpty()) {
            std::map<std::string, std::vector<std::string>> vals;
            for (const auto& in : tc.inputs) {
                vals[in.var.toStdString()] = {in.value.toStdString()};
            }
            std::vector<std::pair<std::string, std::string>> rejected;
            engine.SetTextValues(vals, &rejected);
            if (!rejected.empty()) {
                inputOk = false;
                QStringList errs;
                for (const auto& r : rejected) {
                    errs.append(QStringLiteral("%1: %2")
                                    .arg(QString::fromStdString(r.first),
                                         QString::fromStdString(r.second)));
                }
                cr.passed = false;
                cr.message = QStringLiteral("输入赋值失败: ") + errs.join(QStringLiteral("; "));
            }
        }

        if (inputOk) {
            const int nCycles = std::clamp(tc.cycles, 1, 10000);
            for (int c = 0; c < nCycles; ++c) {
                engine.SingleCycle();
            }

            bool allPass = true;
            int failCount = 0;
            for (const auto& ex : tc.expects) {
                PlcTestAssertionResult ar;
                ar.var = ex.var;
                ar.op = ex.op;
                ar.expected = ex.expected;
                ladderapp::IrValue actual;
                const std::string key = ex.var.toStdString();
                if (!engine.TryGetValue(key, actual)) {
                    ar.passed = false;
                    ar.actual = QStringLiteral("<未定义>");
                    ar.detail = QStringLiteral("变量不存在: %1").arg(ex.var);
                    allPass = false;
                    ++failCount;
                } else {
                    const auto it = varTypes.find(key);
                    const std::string declType = (it != varTypes.end()) ? it->second : std::string();
                    if (!EvaluateExpect(ex, actual, declType, ar)) {
                        allPass = false;
                        ++failCount;
                    }
                }
                cr.assertions.push_back(std::move(ar));
            }
            cr.passed = allPass;
            if (tc.expects.isEmpty()) {
                cr.message = QStringLiteral("已执行 %1 周期（无断言）").arg(nCycles);
            } else if (allPass) {
                cr.message = QStringLiteral("全部 %1 条断言通过").arg(tc.expects.size());
            } else {
                cr.message = QStringLiteral("%1/%2 条断言失败")
                                 .arg(failCount)
                                 .arg(tc.expects.size());
            }
        }

        cr.elapsedMs = static_cast<double>(caseTimer.nsecsElapsed()) / 1e6;
        if (cr.passed) ++report.passed;
        else ++report.failed;
        report.results.push_back(cr);
        if (onProgress && !onProgress(caseIdx, cases.size(), cr)) break;
    }

    report.totalMs = static_cast<double>(suiteTimer.nsecsElapsed()) / 1e6;
    return report;
}

PlcTestManagerDialog::PlcTestManagerDialog(const QVector<PlcTestCase>& initialCases,
                                           RunnerFn runner,
                                           QWidget* parent)
    : QDialog(parent)
    , m_cases(initialCases)
    , m_runner(std::move(runner))
{
    setWindowTitle(tr("PLC 单元测试管理器"));
    resize(860, 560);

    auto* root = new QVBoxLayout(this);

    auto* topBar = new QHBoxLayout;
    m_runAllBtn = new QPushButton(tr("运行全部"), this);
    m_runAllBtn->setObjectName(QStringLiteral("plcTestRunAllBtn"));
    m_cancelBtn = new QPushButton(tr("取消运行"), this);
    m_cancelBtn->setObjectName(QStringLiteral("plcTestCancelBtn"));
    m_cancelBtn->setVisible(false);
    auto* addBtn = new QPushButton(tr("新增用例…"), this);
    addBtn->setObjectName(QStringLiteral("plcTestAddBtn"));
    m_editBtn = new QPushButton(tr("编辑用例…"), this);
    m_editBtn->setObjectName(QStringLiteral("plcTestEditBtn"));
    m_delBtn = new QPushButton(tr("删除用例"), this);
    m_delBtn->setObjectName(QStringLiteral("plcTestDelBtn"));
    auto* importBtn = new QPushButton(tr("导入 JSON…"), this);
    importBtn->setObjectName(QStringLiteral("plcTestImportBtn"));
    auto* exportBtn = new QPushButton(tr("导出 JSON…"), this);
    exportBtn->setObjectName(QStringLiteral("plcTestExportBtn"));

    topBar->addWidget(m_runAllBtn);
    topBar->addWidget(m_cancelBtn);
    topBar->addWidget(addBtn);
    topBar->addWidget(m_editBtn);
    topBar->addWidget(m_delBtn);
    topBar->addStretch();
    topBar->addWidget(importBtn);
    topBar->addWidget(exportBtn);
    root->addLayout(topBar);

    m_summary = new QLabel(this);
    m_summary->setObjectName(QStringLiteral("plcTestSummary"));
    root->addWidget(m_summary);

    m_progress = new QProgressBar(this);
    m_progress->setObjectName(QStringLiteral("plcTestProgress"));
    m_progress->setTextVisible(true);
    m_progress->setVisible(false);
    root->addWidget(m_progress);

    auto* split = new QSplitter(Qt::Vertical, this);

    m_caseTable = new QTableWidget(0, 7, split);
    m_caseTable->setObjectName(QStringLiteral("plcTestCaseTable"));
    m_caseTable->setHorizontalHeaderLabels(
        {tr("用例名称"), tr("启用"), tr("周期"), tr("输入/断言"), tr("状态"), tr("耗时(ms)"), tr("结果摘要")});
    m_caseTable->verticalHeader()->setVisible(false);
    m_caseTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_caseTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_caseTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_caseTable->horizontalHeader()->setStretchLastSection(true);

    m_detailTable = new QTableWidget(0, 6, split);
    m_detailTable->setObjectName(QStringLiteral("plcTestDetailTable"));
    m_detailTable->setHorizontalHeaderLabels(
        {tr("变量"), tr("运算"), tr("期望值"), tr("实际值"), tr("结果"), tr("说明")});
    m_detailTable->verticalHeader()->setVisible(false);
    m_detailTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_detailTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_detailTable->horizontalHeader()->setStretchLastSection(true);

    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 2);
    root->addWidget(split, 1);

    auto* closeBtns = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(closeBtns, &QDialogButtonBox::rejected, this, &QDialog::accept);
    root->addWidget(closeBtns);

    connect(m_runAllBtn, &QPushButton::clicked, this, &PlcTestManagerDialog::runAll);
    connect(m_cancelBtn, &QPushButton::clicked, this, [this] {
        m_cancelRequested = true;
        if (m_cancelBtn) m_cancelBtn->setEnabled(false);
        if (m_summary) m_summary->setText(tr("正在取消测试运行…"));
    });
    connect(addBtn, &QPushButton::clicked, this, &PlcTestManagerDialog::addCase);
    connect(m_editBtn, &QPushButton::clicked, this, &PlcTestManagerDialog::editCase);
    connect(m_delBtn, &QPushButton::clicked, this, &PlcTestManagerDialog::removeCase);
    connect(importBtn, &QPushButton::clicked, this, &PlcTestManagerDialog::importJson);
    connect(exportBtn, &QPushButton::clicked, this, &PlcTestManagerDialog::exportJson);
    connect(m_caseTable, &QTableWidget::currentCellChanged, this,
            [this](int row, int, int, int) { showCaseDetail(row); });
    connect(m_caseTable, &QTableWidget::cellDoubleClicked, this,
            [this](int, int) { editCase(); });

    rebuildCaseTable();
    updateSummary();
}

void PlcTestManagerDialog::rebuildCaseTable()
{
    m_caseTable->setRowCount(m_cases.size());
    for (int i = 0; i < m_cases.size(); ++i) {
        const auto& tc = m_cases[i];
        m_caseTable->setItem(i, 0, new QTableWidgetItem(tc.name));
        m_caseTable->setItem(i, 1, new QTableWidgetItem(tc.enabled ? tr("是") : tr("否")));
        m_caseTable->setItem(i, 2, new QTableWidgetItem(QString::number(tc.cycles)));
        m_caseTable->setItem(
            i, 3,
            new QTableWidgetItem(QStringLiteral("%1 / %2")
                                     .arg(tc.inputs.size())
                                     .arg(tc.expects.size())));
        QString status = tr("未运行");
        QString elapsed = QStringLiteral("-");
        QString msg = tc.description;
        QColor statusColor;
        if (i < m_report.results.size()) {
            const auto& r = m_report.results[i];
            if (r.skipped) {
                status = tr("跳过");
                statusColor = QColor(128, 128, 128);
            } else if (r.passed) {
                status = tr("通过");
                statusColor = QColor(34, 139, 34);
            } else {
                status = tr("失败");
                statusColor = QColor(200, 40, 40);
            }
            elapsed = QString::number(r.elapsedMs, 'f', 2);
            msg = r.message;
        }
        auto* stItem = new QTableWidgetItem(status);
        if (statusColor.isValid()) stItem->setForeground(statusColor);
        m_caseTable->setItem(i, 4, stItem);
        m_caseTable->setItem(i, 5, new QTableWidgetItem(elapsed));
        m_caseTable->setItem(i, 6, new QTableWidgetItem(msg));
    }
    m_caseTable->resizeColumnsToContents();
    if (!m_cases.isEmpty() && m_caseTable->currentRow() < 0) {
        m_caseTable->selectRow(0);
    } else {
        showCaseDetail(m_caseTable->currentRow());
    }
}

void PlcTestManagerDialog::showCaseDetail(int row)
{
    m_detailTable->setRowCount(0);
    if (row < 0 || row >= m_cases.size()) return;
    if (row < m_report.results.size() && !m_report.results[row].assertions.isEmpty()) {
        const auto& asserts = m_report.results[row].assertions;
        m_detailTable->setRowCount(asserts.size());
        for (int i = 0; i < asserts.size(); ++i) {
            const auto& a = asserts[i];
            m_detailTable->setItem(i, 0, new QTableWidgetItem(a.var));
            m_detailTable->setItem(i, 1, new QTableWidgetItem(a.op));
            m_detailTable->setItem(i, 2, new QTableWidgetItem(a.expected));
            m_detailTable->setItem(i, 3, new QTableWidgetItem(a.actual));
            auto* resIt = new QTableWidgetItem(a.passed ? tr("通过") : tr("失败"));
            resIt->setForeground(a.passed ? QColor(34, 139, 34) : QColor(200, 40, 40));
            m_detailTable->setItem(i, 4, resIt);
            m_detailTable->setItem(i, 5, new QTableWidgetItem(a.detail));
        }
    } else {
        const auto& expects = m_cases[row].expects;
        m_detailTable->setRowCount(expects.size());
        for (int i = 0; i < expects.size(); ++i) {
            const auto& ex = expects[i];
            m_detailTable->setItem(i, 0, new QTableWidgetItem(ex.var));
            m_detailTable->setItem(i, 1, new QTableWidgetItem(ex.op));
            m_detailTable->setItem(i, 2, new QTableWidgetItem(ex.expected));
            m_detailTable->setItem(i, 3, new QTableWidgetItem(QStringLiteral("-")));
            m_detailTable->setItem(i, 4, new QTableWidgetItem(tr("未运行")));
            m_detailTable->setItem(i, 5, new QTableWidgetItem(QString()));
        }
    }
    m_detailTable->resizeColumnsToContents();
}

void PlcTestManagerDialog::updateSummary()
{
    if (m_report.results.isEmpty()) {
        m_summary->setText(tr("共 %1 个测试用例（点击「运行全部」在虚拟运行时中隔离执行）")
                               .arg(m_cases.size()));
        return;
    }
    if (!m_report.compileOk) {
        m_summary->setText(tr("编译/装载失败：%1").arg(m_report.compileError.section(QLatin1Char('\n'), 0, 0)));
        return;
    }
    m_summary->setText(tr("共 %1 个用例：%2 通过 / %3 失败 / %4 跳过（总耗时 %5 ms）")
                           .arg(m_report.total)
                           .arg(m_report.passed)
                           .arg(m_report.failed)
                           .arg(m_report.skipped)
                           .arg(QString::number(m_report.totalMs, 'f', 1)));
}

void PlcTestManagerDialog::runAll()
{
    if (m_running || (!m_progressRunner && !m_runner)) return;
    m_running = true;
    m_cancelRequested = false;
    m_report = PlcTestSuiteReport{};
    m_report.total = m_cases.size();
    if (m_runAllBtn) m_runAllBtn->setEnabled(false);
    if (m_cancelBtn) {
        m_cancelBtn->setVisible(true);
        m_cancelBtn->setEnabled(true);
    }
    if (m_progress) {
        m_progress->setRange(0, std::max(1, static_cast<int>(m_cases.size())));
        m_progress->setValue(0);
        m_progress->setVisible(true);
    }
    if (m_summary) m_summary->setText(tr("正在编译并运行测试套件（0 / %1）…").arg(m_cases.size()));
    QCoreApplication::processEvents();

    const bool hasApp = QApplication::instance() != nullptr;
    if (hasApp) QApplication::setOverrideCursor(Qt::WaitCursor);
    auto restoreGuard = [&]() {
        if (hasApp) QApplication::restoreOverrideCursor();
        m_running = false;
        if (m_runAllBtn) m_runAllBtn->setEnabled(true);
        if (m_cancelBtn) m_cancelBtn->setVisible(false);
        if (m_progress) m_progress->setVisible(false);
    };

    if (m_progressRunner) {
        m_report = m_progressRunner(
            m_cases, [this](int done, int total, const PlcTestCaseResult& latest) -> bool {
                m_report.results.push_back(latest);
                if (m_progress) m_progress->setValue(done);
                if (m_summary) {
                    m_summary->setText(tr("正在运行：%1 / %2（%3）")
                                           .arg(done)
                                           .arg(total)
                                           .arg(latest.name));
                }
                rebuildCaseTable();
                QCoreApplication::processEvents();
                return !m_cancelRequested;
            });
    } else {
        m_report = m_runner(m_cases);
    }
    restoreGuard();
    rebuildCaseTable();
    if (m_cancelRequested && m_report.results.size() < m_cases.size()) {
        m_summary->setText(tr("已取消：已完成 %1 / %2 个用例（%3 通过 / %4 失败 / %5 跳过）")
                               .arg(m_report.results.size())
                               .arg(m_cases.size())
                               .arg(m_report.passed)
                               .arg(m_report.failed)
                               .arg(m_report.skipped));
    } else {
        updateSummary();
    }
}

void PlcTestManagerDialog::addCase()
{
    PlcTestCaseEditorDialog dlg(PlcTestCase{}, this);
    if (dlg.exec() != QDialog::Accepted) return;
    m_cases.push_back(dlg.Result());
    m_report = PlcTestSuiteReport{};
    rebuildCaseTable();
    updateSummary();
}

void PlcTestManagerDialog::editCase()
{
    const int row = m_caseTable->currentRow();
    if (row < 0 || row >= m_cases.size()) return;
    PlcTestCaseEditorDialog dlg(m_cases[row], this);
    if (dlg.exec() != QDialog::Accepted) return;
    m_cases[row] = dlg.Result();
    m_report = PlcTestSuiteReport{};
    rebuildCaseTable();
    updateSummary();
}

void PlcTestManagerDialog::removeCase()
{
    const int row = m_caseTable->currentRow();
    if (row < 0 || row >= m_cases.size()) return;
    m_cases.removeAt(row);
    m_report = PlcTestSuiteReport{};
    rebuildCaseTable();
    updateSummary();
}

void PlcTestManagerDialog::importJson()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("导入 PLC 测试套件"), QString(), tr("JSON 文件 (*.json)"));
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("导入失败"), tr("无法打开文件：%1").arg(path));
        return;
    }
    QJsonParseError jerr;
    const QJsonDocument jd = QJsonDocument::fromJson(f.readAll(), &jerr);
    if (jerr.error != QJsonParseError::NoError || !jd.isObject()) {
        QMessageBox::warning(this, tr("导入失败"), tr("JSON 解析失败：%1").arg(jerr.errorString()));
        return;
    }
    QString err;
    QVector<PlcTestCase> loaded;
    if (!PlcTestSuiteFromJson(jd.object(), loaded, &err)) {
        QMessageBox::warning(this, tr("导入失败"), err);
        return;
    }
    m_cases = std::move(loaded);
    m_report = PlcTestSuiteReport{};
    rebuildCaseTable();
    updateSummary();
}

void PlcTestManagerDialog::exportJson()
{
    const QString path = QFileDialog::getSaveFileName(
        this, tr("导出 PLC 测试套件"), QStringLiteral("plc_tests.json"),
        tr("JSON 文件 (*.json)"));
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, tr("导出失败"), tr("无法写入文件：%1").arg(path));
        return;
    }
    const QJsonDocument jd(PlcTestSuiteToJson(m_cases));
    f.write(jd.toJson(QJsonDocument::Indented));
}
