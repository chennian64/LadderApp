#include "GitControlDialog.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

QVector<GitStatusEntry> ParseGitStatusPorcelain(const QString& text)
{
    QVector<GitStatusEntry> out;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (QString line : lines) {
        if (line.endsWith(QLatin1Char('\r'))) line.chop(1);
        if (line.size() < 4) continue;
        GitStatusEntry e;
        e.xy = line.left(2);
        e.path = line.mid(3).trimmed();
        if (e.path.size() >= 2 && e.path.startsWith(QLatin1Char('"')) &&
            e.path.endsWith(QLatin1Char('"'))) {
            e.path = e.path.mid(1, e.path.size() - 2);
        }
        if (!e.path.isEmpty()) out.push_back(std::move(e));
    }
    return out;
}

QVector<GitLogEntry> ParseGitLogLines(const QString& text)
{
    QVector<GitLogEntry> out;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (QString line : lines) {
        if (line.endsWith(QLatin1Char('\r'))) line.chop(1);
        if (line.isEmpty()) continue;
        const QStringList parts = line.split(QChar(0x1f));
        if (parts.size() < 4) continue;
        GitLogEntry e;
        e.shortHash = parts[0];
        e.date = parts[1];
        e.author = parts[2];
        e.subject = parts.mid(3).join(QStringLiteral(" "));
        out.push_back(std::move(e));
    }
    return out;
}

GitRunResult RunGitCommand(const QString& workDir, const QStringList& args, int timeoutMs)
{
    GitRunResult res;
    QProcess proc;
    if (!workDir.isEmpty()) proc.setWorkingDirectory(workDir);
    QStringList fullArgs;
    fullArgs << QStringLiteral("-c") << QStringLiteral("core.quotepath=false");
    fullArgs.append(args);
    proc.start(QStringLiteral("git"), fullArgs);
    if (!proc.waitForStarted(3000)) {
        res.stderrText = QStringLiteral("无法启动 git 命令（请确认已安装 Git 并加入 PATH）");
        return res;
    }
    if (!proc.waitForFinished(timeoutMs)) {
        proc.kill();
        proc.waitForFinished(1000);
        res.stderrText = QStringLiteral("git 命令执行超时");
        return res;
    }
    res.exitCode = proc.exitCode();
    res.ok = (proc.exitStatus() == QProcess::NormalExit && res.exitCode == 0);
    res.stdoutText = QString::fromUtf8(proc.readAllStandardOutput());
    res.stderrText = QString::fromUtf8(proc.readAllStandardError());
    return res;
}

QString FindGitRepoRoot(const QString& startDir)
{
    if (startDir.isEmpty()) return QString();
    const GitRunResult r =
        RunGitCommand(startDir, {QStringLiteral("rev-parse"), QStringLiteral("--show-toplevel")});
    if (!r.ok) return QString();
    return QDir::cleanPath(r.stdoutText.trimmed());
}

QString GitCurrentBranch(const QString& repoDir)
{
    if (repoDir.isEmpty()) return QString();
    const GitRunResult r = RunGitCommand(
        repoDir, {QStringLiteral("rev-parse"), QStringLiteral("--abbrev-ref"), QStringLiteral("HEAD")});
    if (r.ok && !r.stdoutText.trimmed().isEmpty()) {
        return r.stdoutText.trimmed();
    }
    // 新初始化尚无提交的仓库：读 symbolic-ref
    const GitRunResult s = RunGitCommand(
        repoDir, {QStringLiteral("symbolic-ref"), QStringLiteral("--short"), QStringLiteral("HEAD")});
    return s.ok ? s.stdoutText.trimmed() : QStringLiteral("(未初始化提交)");
}

GitControlDialog::GitControlDialog(const QString& workDir, QWidget* parent)
    : QDialog(parent)
    , m_workDir(workDir.isEmpty() ? QDir::currentPath() : workDir)
{
    setWindowTitle(tr("版本控制（Git）"));
    resize(920, 620);

    auto* root = new QVBoxLayout(this);

    auto* headerRow = new QHBoxLayout;
    m_repoLabel = new QLabel(this);
    m_repoLabel->setObjectName(QStringLiteral("gitRepoLabel"));
    m_repoLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_initBtn = new QPushButton(tr("初始化仓库"), this);
    m_initBtn->setObjectName(QStringLiteral("gitInitBtn"));
    m_refreshBtn = new QPushButton(tr("刷新"), this);
    m_refreshBtn->setObjectName(QStringLiteral("gitRefreshBtn"));
    headerRow->addWidget(m_repoLabel, 1);
    headerRow->addWidget(m_initBtn);
    headerRow->addWidget(m_refreshBtn);
    root->addLayout(headerRow);

    auto* split = new QSplitter(Qt::Vertical, this);

    // 上半区：变更状态 + 暂存/提交
    auto* topPane = new QWidget(split);
    auto* topLay = new QVBoxLayout(topPane);
    topLay->setContentsMargins(0, 0, 0, 0);

    auto* actionRow = new QHBoxLayout;
    m_stageBtn = new QPushButton(tr("暂存选中"), topPane);
    m_stageBtn->setObjectName(QStringLiteral("gitStageBtn"));
    m_stageAllBtn = new QPushButton(tr("全部暂存"), topPane);
    m_stageAllBtn->setObjectName(QStringLiteral("gitStageAllBtn"));
    m_unstageBtn = new QPushButton(tr("取消暂存"), topPane);
    m_unstageBtn->setObjectName(QStringLiteral("gitUnstageBtn"));
    actionRow->addWidget(m_stageBtn);
    actionRow->addWidget(m_stageAllBtn);
    actionRow->addWidget(m_unstageBtn);
    actionRow->addStretch();
    topLay->addLayout(actionRow);

    m_statusTable = new QTableWidget(0, 2, topPane);
    m_statusTable->setObjectName(QStringLiteral("gitStatusTable"));
    m_statusTable->setHorizontalHeaderLabels({tr("状态"), tr("文件路径")});
    m_statusTable->verticalHeader()->setVisible(false);
    m_statusTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_statusTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_statusTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_statusTable->horizontalHeader()->setStretchLastSection(true);
    topLay->addWidget(m_statusTable, 1);

    auto* commitRow = new QHBoxLayout;
    m_commitMsg = new QLineEdit(topPane);
    m_commitMsg->setObjectName(QStringLiteral("gitCommitMsgEdit"));
    m_commitMsg->setPlaceholderText(tr("输入提交说明（将提交已暂存的变更）…"));
    m_commitBtn = new QPushButton(tr("提交"), topPane);
    m_commitBtn->setObjectName(QStringLiteral("gitCommitBtn"));
    commitRow->addWidget(m_commitMsg, 1);
    commitRow->addWidget(m_commitBtn);
    topLay->addLayout(commitRow);

    // 下半区：差异预览 + 提交历史
    auto* bottomTabs = new QTabWidget(split);
    m_diffView = new QPlainTextEdit(bottomTabs);
    m_diffView->setObjectName(QStringLiteral("gitDiffView"));
    m_diffView->setReadOnly(true);
    m_diffView->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));

    m_logTable = new QTableWidget(0, 4, bottomTabs);
    m_logTable->setObjectName(QStringLiteral("gitLogTable"));
    m_logTable->setHorizontalHeaderLabels({tr("提交"), tr("日期"), tr("作者"), tr("说明")});
    m_logTable->verticalHeader()->setVisible(false);
    m_logTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_logTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_logTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_logTable->horizontalHeader()->setStretchLastSection(true);

    bottomTabs->addTab(m_diffView, tr("差异 / 详情"));
    bottomTabs->addTab(m_logTable, tr("提交历史"));

    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 2);
    root->addWidget(split, 1);

    auto* closeBtns = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(closeBtns, &QDialogButtonBox::rejected, this, &QDialog::accept);
    root->addWidget(closeBtns);

    connect(m_initBtn, &QPushButton::clicked, this, &GitControlDialog::initRepository);
    connect(m_refreshBtn, &QPushButton::clicked, this, &GitControlDialog::RefreshAll);
    connect(m_stageBtn, &QPushButton::clicked, this, &GitControlDialog::stageSelected);
    connect(m_stageAllBtn, &QPushButton::clicked, this, &GitControlDialog::stageAll);
    connect(m_unstageBtn, &QPushButton::clicked, this, &GitControlDialog::unstageSelected);
    connect(m_commitBtn, &QPushButton::clicked, this, &GitControlDialog::commitStaged);
    connect(m_statusTable, &QTableWidget::currentCellChanged, this,
            [this](int row, int, int, int) { showStatusDiff(row); });
    connect(m_logTable, &QTableWidget::currentCellChanged, this,
            [this](int row, int, int, int) { showLogDetail(row); });

    RefreshAll();
}

void GitControlDialog::RefreshAll()
{
    m_repoRoot = FindGitRepoRoot(m_workDir);
    const bool inRepo = !m_repoRoot.isEmpty();

    m_initBtn->setEnabled(!inRepo);
    m_stageBtn->setEnabled(inRepo);
    m_stageAllBtn->setEnabled(inRepo);
    m_unstageBtn->setEnabled(inRepo);
    m_commitMsg->setEnabled(inRepo);
    m_commitBtn->setEnabled(inRepo);

    m_status.clear();
    m_logs.clear();
    m_statusTable->setRowCount(0);
    m_logTable->setRowCount(0);

    if (!inRepo) {
        m_repoLabel->setText(tr("目录未纳入 Git 管理：%1").arg(QDir::toNativeSeparators(m_workDir)));
        m_diffView->setPlainText(tr("点击右上角「初始化仓库」可在当前工程目录创建本地 Git 仓库。"));
        return;
    }

    const QString branch = GitCurrentBranch(m_repoRoot);
    m_repoLabel->setText(tr("仓库：%1  |  分支：%2")
                             .arg(QDir::toNativeSeparators(m_repoRoot), branch));

    const GitRunResult st =
        RunGitCommand(m_repoRoot, {QStringLiteral("status"), QStringLiteral("--porcelain=v1"),
                                   QStringLiteral("-uall")});
    if (st.ok) {
        m_status = ParseGitStatusPorcelain(st.stdoutText);
        m_statusTable->setRowCount(m_status.size());
        for (int i = 0; i < m_status.size(); ++i) {
            m_statusTable->setItem(i, 0, new QTableWidgetItem(m_status[i].xy));
            m_statusTable->setItem(i, 1, new QTableWidgetItem(m_status[i].path));
        }
        m_statusTable->resizeColumnsToContents();
    }

    const GitRunResult lg = RunGitCommand(
        m_repoRoot,
        {QStringLiteral("log"), QStringLiteral("-n"), QStringLiteral("30"),
         QStringLiteral("--date=short"),
         QStringLiteral("--format=%h%x1f%ad%x1f%an%x1f%s")});
    if (lg.ok) {
        m_logs = ParseGitLogLines(lg.stdoutText);
        m_logTable->setRowCount(m_logs.size());
        for (int i = 0; i < m_logs.size(); ++i) {
            m_logTable->setItem(i, 0, new QTableWidgetItem(m_logs[i].shortHash));
            m_logTable->setItem(i, 1, new QTableWidgetItem(m_logs[i].date));
            m_logTable->setItem(i, 2, new QTableWidgetItem(m_logs[i].author));
            m_logTable->setItem(i, 3, new QTableWidgetItem(m_logs[i].subject));
        }
        m_logTable->resizeColumnsToContents();
    }

    if (m_status.isEmpty()) {
        m_diffView->setPlainText(tr("工作区干净，没有未提交的变更。"));
    } else {
        m_statusTable->selectRow(0);
    }
}

void GitControlDialog::initRepository()
{
    const GitRunResult r = RunGitCommand(m_workDir, {QStringLiteral("init")});
    if (!r.ok) {
        QMessageBox::warning(this, tr("初始化失败"),
                             r.stderrText.isEmpty() ? r.stdoutText : r.stderrText);
        return;
    }
    RefreshAll();
}

void GitControlDialog::stageSelected()
{
    const int row = m_statusTable->currentRow();
    if (row < 0 || row >= m_status.size()) return;
    const GitRunResult r =
        RunGitCommand(m_repoRoot, {QStringLiteral("add"), QStringLiteral("--"), m_status[row].path});
    if (!r.ok) {
        QMessageBox::warning(this, tr("暂存失败"), r.stderrText);
        return;
    }
    RefreshAll();
}

void GitControlDialog::stageAll()
{
    const GitRunResult r = RunGitCommand(m_repoRoot, {QStringLiteral("add"), QStringLiteral("-A")});
    if (!r.ok) {
        QMessageBox::warning(this, tr("全部暂存失败"), r.stderrText);
        return;
    }
    RefreshAll();
}

void GitControlDialog::unstageSelected()
{
    const int row = m_statusTable->currentRow();
    if (row < 0 || row >= m_status.size()) return;
    const GitRunResult r = RunGitCommand(
        m_repoRoot, {QStringLiteral("reset"), QStringLiteral("HEAD"), QStringLiteral("--"),
                     m_status[row].path});
    if (!r.ok) {
        // 尚无 HEAD 提交时改用 rm --cached
        const GitRunResult r2 = RunGitCommand(
            m_repoRoot, {QStringLiteral("rm"), QStringLiteral("--cached"), QStringLiteral("--"),
                         m_status[row].path});
        if (!r2.ok) {
            QMessageBox::warning(this, tr("取消暂存失败"), r2.stderrText);
            return;
        }
    }
    RefreshAll();
}

void GitControlDialog::commitStaged()
{
    const QString msg = m_commitMsg->text().trimmed();
    if (msg.isEmpty()) {
        QMessageBox::warning(this, tr("提交"), tr("请先输入提交说明。"));
        return;
    }
    const GitRunResult r =
        RunGitCommand(m_repoRoot, {QStringLiteral("commit"), QStringLiteral("-m"), msg});
    if (!r.ok) {
        QMessageBox::warning(this, tr("提交失败"),
                             r.stderrText.isEmpty() ? r.stdoutText : r.stderrText);
        return;
    }
    m_commitMsg->clear();
    RefreshAll();
}

void GitControlDialog::showStatusDiff(int row)
{
    if (row < 0 || row >= m_status.size() || m_repoRoot.isEmpty()) return;
    const QString path = m_status[row].path;
    const GitRunResult unstaged =
        RunGitCommand(m_repoRoot, {QStringLiteral("diff"), QStringLiteral("--"), path});
    const GitRunResult staged = RunGitCommand(
        m_repoRoot, {QStringLiteral("diff"), QStringLiteral("--cached"), QStringLiteral("--"), path});
    QString combined;
    if (!staged.stdoutText.isEmpty()) {
        combined += tr("=== 已暂存差异 ===\n") + staged.stdoutText + QLatin1Char('\n');
    }
    if (!unstaged.stdoutText.isEmpty()) {
        combined += tr("=== 工作区差异 ===\n") + unstaged.stdoutText;
    }
    if (combined.trimmed().isEmpty()) {
        combined = tr("文件 %1 为新增未跟踪或无文本差异（状态：%2）。").arg(path, m_status[row].xy);
    }
    m_diffView->setPlainText(combined);
}

void GitControlDialog::showLogDetail(int row)
{
    if (row < 0 || row >= m_logs.size() || m_repoRoot.isEmpty()) return;
    const GitRunResult r = RunGitCommand(
        m_repoRoot, {QStringLiteral("show"), QStringLiteral("--stat"), m_logs[row].shortHash});
    if (r.ok) m_diffView->setPlainText(r.stdoutText);
}
