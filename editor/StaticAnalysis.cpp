#include "StaticAnalysis.h"

#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QTableWidget>
#include <QTextStream>
#include <QVBoxLayout>

#include "CrossRefIndex.h"
#include "VarScope.h"
#include "ladderapp/common/ProjectDoc.hpp"
#include "ladderapp/common/StDecl.hpp"

namespace {

QString Utf8(const std::string& s) { return QString::fromStdString(s); }

QString SeverityLabel(StaticSeverity s)
{
    switch (s) {
        case StaticSeverity::Error:   return QObject::tr("错误");
        case StaticSeverity::Warning: return QObject::tr("警告");
        case StaticSeverity::Info:    return QObject::tr("提示");
    }
    return QObject::tr("提示");
}

int CountNonEmptyLines(const QString& text)
{
    int count = 0;
    for (const QString& line : text.split(QLatin1Char('\n'))) {
        if (!line.trimmed().isEmpty()) ++count;
    }
    return count;
}

bool HasExecutableTextBody(const QString& text)
{
    bool inVar = false;
    for (const QString& raw : text.split(QLatin1Char('\n'))) {
        const QString t = raw.trimmed();
        if (t.isEmpty() || t.startsWith(QLatin1String("//"))) continue;
        const QString up = t.toUpper();
        if (up.startsWith(QLatin1String("VAR")) && !up.startsWith(QLatin1String("VAR_")) &&
            (up == QLatin1String("VAR") || up.startsWith(QLatin1String("VAR ")))) {
            inVar = true;
            continue;
        }
        if (up.startsWith(QLatin1String("VAR_INPUT")) ||
            up.startsWith(QLatin1String("VAR_OUTPUT")) ||
            up.startsWith(QLatin1String("VAR_IN_OUT")) ||
            up.startsWith(QLatin1String("VAR_TEMP")) ||
            up.startsWith(QLatin1String("VAR_GLOBAL")) ||
            up.startsWith(QLatin1String("VAR_EXTERNAL"))) {
            inVar = true;
            continue;
        }
        if (up.startsWith(QLatin1String("END_VAR"))) {
            inVar = false;
            continue;
        }
        if (inVar) continue;
        if (up.startsWith(QLatin1String("PROGRAM ")) ||
            up.startsWith(QLatin1String("FUNCTION_BLOCK ")) ||
            up.startsWith(QLatin1String("FUNCTION ")) ||
            up == QLatin1String("END_PROGRAM") ||
            up == QLatin1String("END_FUNCTION_BLOCK") ||
            up == QLatin1String("END_FUNCTION")) {
            continue;
        }
        return true;
    }
    return false;
}

bool IsPouEmpty(const ladderapp::PouDoc& p)
{
    switch (p.language) {
        case ladderapp::PouLanguage::St:
        case ladderapp::PouLanguage::Il:
            return !HasExecutableTextBody(Utf8(p.text));
        case ladderapp::PouLanguage::Ld:
            if (!p.ladder.is_object() || !p.ladder.contains("Program")) return true;
            return !p.ladder.at("Program").is_array() || p.ladder.at("Program").empty();
        case ladderapp::PouLanguage::Fbd:
            return !p.fbd.is_object() || !p.fbd.contains("nodes") ||
                   !p.fbd.at("nodes").is_array() || p.fbd.at("nodes").empty();
        case ladderapp::PouLanguage::Sfc:
            return !p.sfc.is_object() || !p.sfc.contains("steps") ||
                   !p.sfc.at("steps").is_array() || p.sfc.at("steps").empty();
        case ladderapp::PouLanguage::Cfc:
            return !p.cfc.is_object() || !p.cfc.contains("items") ||
                   !p.cfc.at("items").is_array() || p.cfc.at("items").empty();
        case ladderapp::PouLanguage::Ir:
            return false;
    }
    return false;
}

bool IsLocalOnlyClass(const std::string& cls)
{
    const QString up = Utf8(cls).trimmed().toUpper();
    return up.isEmpty() || up == QLatin1String("VAR") || up == QLatin1String("VAR_TEMP");
}

}  // namespace

StaticReport RunStaticAnalysis(const ladderapp::ProjectDoc& doc, const VarScope& scope)
{
    StaticReport report;
    StaticMetrics& m = report.metrics;
    m.pouCount = static_cast<int>(doc.pous.size());
    m.globalVarCount = static_cast<int>(doc.globals.size());
    m.taskCount = static_cast<int>(doc.tasks.size());
    m.alarmCount = static_cast<int>(doc.alarms.FlatAlarms().size());
    m.visuPageCount = static_cast<int>(doc.visualizations.pages.size());
    for (const auto& pg : doc.visualizations.pages)
        m.visuElementCount += static_cast<int>(pg.elements.size());

    // 1. 统计全工程交叉引用命中集合
    const QVector<CrossRefHit> hits = BuildCrossIndex(doc, scope);
    QSet<QString> usedGlobals;
    QHash<QString, QSet<QString>> usedLocals;  // pouLower -> set of varLower
    const QString globalLabel = QObject::tr("全局");
    for (const auto& h : hits) {
        if (h.declaredBy == globalLabel) {
            usedGlobals.insert(h.var.toLower());
        } else {
            usedLocals[h.declaredBy.toLower()].insert(h.var.toLower());
        }
    }

    // 2. 补充非代码子系统对全局变量的引用（可视化/报警/配方/Trace/事件任务）
    auto markGlobalRef = [&usedGlobals](const std::string& raw) {
        const QString s = Utf8(raw).trimmed().toLower();
        if (!s.isEmpty()) usedGlobals.insert(s);
    };
    for (const auto& pg : doc.visualizations.pages) {
        for (const auto& el : pg.elements) {
            markGlobalRef(el.var);
            markGlobalRef(el.invisibleVar);
            markGlobalRef(el.colorVar);
            markGlobalRef(el.disableVar);
            markGlobalRef(el.xOffsetVar);
            markGlobalRef(el.yOffsetVar);
            markGlobalRef(el.alarmSortColumnVar);
            markGlobalRef(el.alarmSortDirVar);
        }
    }
    for (const auto& a : doc.alarms.FlatAlarms()) {
        markGlobalRef(a.var);
        for (const auto& lv : a.latchVars) markGlobalRef(lv);
    }
    for (const auto& g : doc.recipes.groups) {
        for (const auto& pr : g.params) markGlobalRef(pr.var);
    }
    for (const auto& tr : doc.traces) {
        markGlobalRef(tr.triggerVar);
        for (const auto& v : tr.vars) markGlobalRef(v);
    }
    for (const auto& tk : doc.tasks) markGlobalRef(tk.eventVar);

    // SA001: 未使用全局变量
    for (const auto& g : doc.globals) {
        const QString name = Utf8(g.name).trimmed();
        if (name.isEmpty()) continue;
        if (!usedGlobals.contains(name.toLower())) {
            report.findings.push_back(StaticFinding{
                QStringLiteral("SA001"), StaticSeverity::Warning, globalLabel, name,
                QObject::tr("全局变量「%1」(%2) 未在任何 POU、可视化、报警、配方或 Trace 中引用")
                    .arg(name, Utf8(g.type))});
        }
    }

    // 收集任务调度表与 POU 名集合
    QSet<QString> existingPous;
    for (const auto& p : doc.pous) existingPous.insert(Utf8(p.name).toLower());

    QSet<QString> scheduledPous;
    for (const auto& tk : doc.tasks) {
        const QString tkName = Utf8(tk.name);
        for (const auto& pn : tk.pous) {
            const QString qpn = Utf8(pn).trimmed();
            if (qpn.isEmpty()) continue;
            scheduledPous.insert(qpn.toLower());
            // SA005: 任务引用不存在的 POU
            if (!existingPous.contains(qpn.toLower())) {
                report.findings.push_back(StaticFinding{
                    QStringLiteral("SA005"), StaticSeverity::Error,
                    QObject::tr("任务"), tkName,
                    QObject::tr("任务「%1」引用了不存在的 POU「%2」").arg(tkName, qpn)});
            }
        }
    }

    // 逐 POU 分析与度量
    for (const auto& p : doc.pous) {
        const QString pouName = Utf8(p.name);
        const QString pouLow = pouName.toLower();
        switch (p.language) {
            case ladderapp::PouLanguage::St:  ++m.stPouCount; break;
            case ladderapp::PouLanguage::Ld:  ++m.ldPouCount; break;
            case ladderapp::PouLanguage::Fbd: ++m.fbdPouCount; break;
            case ladderapp::PouLanguage::Sfc: ++m.sfcPouCount; break;
            case ladderapp::PouLanguage::Cfc: ++m.cfcPouCount; break;
            case ladderapp::PouLanguage::Il:  ++m.ilPouCount; break;
            case ladderapp::PouLanguage::Ir:  break;
        }

        if (p.language == ladderapp::PouLanguage::St ||
            p.language == ladderapp::PouLanguage::Il) {
            const int lines = CountNonEmptyLines(Utf8(p.text));
            m.totalCodeLines += lines;
            if (lines > 300) {
                report.findings.push_back(StaticFinding{
                    QStringLiteral("SA006"), StaticSeverity::Info, pouName, pouName,
                    QObject::tr("POU「%1」非空代码达 %2 行（建议拆分以提升可维护性）")
                        .arg(pouName).arg(lines)});
            }
        }

        // 收集局部声明并检查 SA002
        std::vector<ladderapp::VarDecl> decls;
        if (p.language == ladderapp::PouLanguage::St ||
            p.language == ladderapp::PouLanguage::Il) {
            auto parsed = ladderapp::ParseStDecls(p.text).vars;
            decls.insert(decls.end(), parsed.begin(), parsed.end());
        }
        decls.insert(decls.end(), p.vars.begin(), p.vars.end());
        QSet<QString> seenLocals;
        const QSet<QString> usedInPou = usedLocals.value(pouLow);
        for (const auto& v : decls) {
            const QString vn = Utf8(v.name).trimmed();
            if (vn.isEmpty()) continue;
            const QString vlow = vn.toLower();
            if (seenLocals.contains(vlow)) continue;
            seenLocals.insert(vlow);
            ++m.localVarCount;
            if (IsLocalOnlyClass(v.cls) && !usedInPou.contains(vlow)) {
                report.findings.push_back(StaticFinding{
                    QStringLiteral("SA002"), StaticSeverity::Warning, pouName, vn,
                    QObject::tr("局部变量「%1」(%2) 在 POU「%3」中未被使用")
                        .arg(vn, Utf8(v.type), pouName)});
            }
        }

        // SA003: 空实现 POU
        if (IsPouEmpty(p)) {
            report.findings.push_back(StaticFinding{
                QStringLiteral("SA003"), StaticSeverity::Warning, pouName, pouName,
                QObject::tr("POU「%1」实现体为空").arg(pouName)});
        }

        // SA004: 未调度 PROGRAM
        if (p.kind == ladderapp::PouKind::Program && !doc.tasks.empty() &&
            doc.configText.empty() && !scheduledPous.contains(pouLow)) {
            report.findings.push_back(StaticFinding{
                QStringLiteral("SA004"), StaticSeverity::Warning, pouName, pouName,
                QObject::tr("程序「%1」未绑定到任何任务（不会被周期调度执行）").arg(pouName)});
        }
    }

    return report;
}

StaticAnalysisDialog::StaticAnalysisDialog(const StaticReport& initial,
                                           std::function<StaticReport()> rerunFn,
                                           QWidget* parent)
    : QDialog(parent), m_rerunFn(std::move(rerunFn))
{
    setWindowTitle(tr("静态分析与代码度量"));
    resize(860, 520);

    auto* root = new QVBoxLayout(this);
    m_metricsLabel = new QLabel(this);
    m_metricsLabel->setObjectName(QStringLiteral("staticMetricsLabel"));
    m_metricsLabel->setWordWrap(true);
    root->addWidget(m_metricsLabel);

    auto* bar = new QHBoxLayout;
    bar->addWidget(new QLabel(tr("级别："), this));
    m_severityFilter = new QComboBox(this);
    m_severityFilter->setObjectName(QStringLiteral("staticSeverityFilter"));
    m_severityFilter->addItem(tr("全部"), -1);
    m_severityFilter->addItem(tr("仅错误"), int(StaticSeverity::Error));
    m_severityFilter->addItem(tr("仅警告"), int(StaticSeverity::Warning));
    m_severityFilter->addItem(tr("仅提示"), int(StaticSeverity::Info));
    bar->addWidget(m_severityFilter);

    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("staticSearch"));
    m_search->setPlaceholderText(tr("按规则 / 作用域 / 目标 / 说明过滤…"));
    m_search->setClearButtonEnabled(true);
    bar->addWidget(m_search, 1);

    auto* rerunBtn = new QPushButton(tr("重新分析"), this);
    rerunBtn->setObjectName(QStringLiteral("staticRerun"));
    rerunBtn->setEnabled(static_cast<bool>(m_rerunFn));
    auto* exportBtn = new QPushButton(tr("导出 CSV…"), this);
    exportBtn->setObjectName(QStringLiteral("staticExportCsv"));
    bar->addWidget(rerunBtn);
    bar->addWidget(exportBtn);
    root->addLayout(bar);

    m_table = new QTableWidget(0, 5, this);
    m_table->setObjectName(QStringLiteral("staticTable"));
    m_table->setHorizontalHeaderLabels({tr("规则"), tr("级别"), tr("作用域"), tr("目标"), tr("说明")});
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->verticalHeader()->setVisible(false);
    m_table->setColumnWidth(0, 72);
    m_table->setColumnWidth(1, 64);
    m_table->setColumnWidth(2, 120);
    m_table->setColumnWidth(3, 140);
    m_table->horizontalHeader()->setStretchLastSection(true);
    root->addWidget(m_table, 1);

    connect(m_severityFilter, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { applyFilter(); });
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString&) { applyFilter(); });
    connect(rerunBtn, &QPushButton::clicked, this, [this] {
        if (m_rerunFn) SetReport(m_rerunFn());
    });
    connect(exportBtn, &QPushButton::clicked, this, [this] { exportCsv(); });
    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (row < 0 || row >= m_table->rowCount()) return;
        const QTableWidgetItem* scopeItem = m_table->item(row, 2);
        if (scopeItem == nullptr) return;
        const QString sc = scopeItem->text();
        if (sc != tr("全局") && sc != tr("任务")) emit jumpToPou(sc);
    });

    SetReport(initial);
}

void StaticAnalysisDialog::SetReport(const StaticReport& report)
{
    m_report = report;
    int errCnt = 0, warnCnt = 0, infoCnt = 0;
    for (const auto& f : m_report.findings) {
        if (f.severity == StaticSeverity::Error) ++errCnt;
        else if (f.severity == StaticSeverity::Warning) ++warnCnt;
        else ++infoCnt;
    }
    const StaticMetrics& m = m_report.metrics;
    m_metricsLabel->setText(
        tr("工程度量：POU %1 个（ST %2 / LD %3 / FBD %4 / SFC %5 / CFC %6 / IL %7）· "
           "全局变量 %8 · 局部变量 %9 · 文本代码 %10 行 · 任务 %11 · 报警 %12 · 可视化 %13 页（%14 元素）\n"
           "发现项：共 %15 条（错误 %16 / 警告 %17 / 提示 %18）")
            .arg(m.pouCount).arg(m.stPouCount).arg(m.ldPouCount).arg(m.fbdPouCount)
            .arg(m.sfcPouCount).arg(m.cfcPouCount).arg(m.ilPouCount)
            .arg(m.globalVarCount).arg(m.localVarCount).arg(m.totalCodeLines)
            .arg(m.taskCount).arg(m.alarmCount).arg(m.visuPageCount).arg(m.visuElementCount)
            .arg(m_report.findings.size()).arg(errCnt).arg(warnCnt).arg(infoCnt));
    applyFilter();
}

int StaticAnalysisDialog::VisibleFindingCount() const
{
    return m_table != nullptr ? m_table->rowCount() : 0;
}

void StaticAnalysisDialog::applyFilter()
{
    const int wantSev = m_severityFilter->currentData().toInt();
    const QString kw = m_search->text().trimmed().toLower();
    m_table->setRowCount(0);
    for (const auto& f : m_report.findings) {
        if (wantSev >= 0 && int(f.severity) != wantSev) continue;
        const QString sevText = SeverityLabel(f.severity);
        if (!kw.isEmpty()) {
            const QString hay = (f.ruleId + QLatin1Char(' ') + sevText + QLatin1Char(' ') +
                                 f.scope + QLatin1Char(' ') + f.target + QLatin1Char(' ') +
                                 f.message).toLower();
            if (!hay.contains(kw)) continue;
        }
        const int row = m_table->rowCount();
        m_table->insertRow(row);
        m_table->setItem(row, 0, new QTableWidgetItem(f.ruleId));
        m_table->setItem(row, 1, new QTableWidgetItem(sevText));
        m_table->setItem(row, 2, new QTableWidgetItem(f.scope));
        m_table->setItem(row, 3, new QTableWidgetItem(f.target));
        m_table->setItem(row, 4, new QTableWidgetItem(f.message));
    }
}

void StaticAnalysisDialog::exportCsv()
{
    const QString path = QFileDialog::getSaveFileName(
        this, tr("导出静态分析报告"), QStringLiteral("static_analysis.csv"),
        tr("CSV 文件 (*.csv);;所有文件 (*)"));
    if (path.isEmpty()) return;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        QMessageBox::warning(this, tr("导出失败"), tr("无法写入文件「%1」").arg(path));
        return;
    }
    QTextStream out(&file);
    out.setGenerateByteOrderMark(true);
    out << "Rule,Severity,Scope,Target,Message\n";
    auto csvEsc = [](QString s) {
        s.replace(QLatin1Char('"'), QStringLiteral("\"\""));
        return QLatin1Char('"') + s + QLatin1Char('"');
    };
    for (int r = 0; r < m_table->rowCount(); ++r) {
        out << csvEsc(m_table->item(r, 0)->text()) << ','
            << csvEsc(m_table->item(r, 1)->text()) << ','
            << csvEsc(m_table->item(r, 2)->text()) << ','
            << csvEsc(m_table->item(r, 3)->text()) << ','
            << csvEsc(m_table->item(r, 4)->text()) << '\n';
    }
}
