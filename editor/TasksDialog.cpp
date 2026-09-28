// 任务配置编辑对话框实现：左任务列表 + 右表单（名称/周期/优先级 + 程序顺序）。
#include "TasksDialog.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {

const QRegularExpressionValidator* IdentValidator()
{
    static const QRegularExpressionValidator v(
        QRegularExpression(QStringLiteral("[A-Za-z_][A-Za-z0-9_]*")));
    return &v;
}

QString IntervalText(int us)
{
    if (us <= 0) return QObject::tr("跟随 EtherCAT");
    if (us % 1000 == 0) return QObject::tr("%1 ms").arg(us / 1000);
    return QObject::tr("%1 μs").arg(us);
}

} // namespace

TasksDialog::TasksDialog(const std::vector<ladderapp::TaskConfig>& initial,
                         const std::vector<ladderapp::PouDoc>& pous, QWidget* parent,
                         bool embedded)
    : QDialog(parent), m_embedded(embedded)
{
    if (!embedded) {
        setWindowTitle(tr("任务配置"));
        setModal(true);
    }
    SetPrograms(pous);
    m_tasks = initial;

    // ---- 左：任务列表 ----
    auto* leftLay = new QVBoxLayout;
    leftLay->addWidget(new QLabel(tr("任务（按列表顺序执行）"), this));
    m_taskList = new QListWidget(this);
    m_taskList->setUniformItemSizes(true);
    leftLay->addWidget(m_taskList, 1);
    auto* taskBtns = new QHBoxLayout;
    auto* addBtn = new QPushButton(tr("添加任务"), this);
    auto* delBtn = new QPushButton(tr("删除任务"), this);
    taskBtns->addWidget(addBtn);
    taskBtns->addWidget(delBtn);
    leftLay->addLayout(taskBtns);

    // ---- 右：任务详情 ----
    auto* detailLay = new QVBoxLayout;
    auto* form = new QFormLayout;
    m_name = new QLineEdit(this);
    m_name->setValidator(IdentValidator());
    form->addRow(tr("任务名"), m_name);
    m_interval = new QSpinBox(this);
    m_interval->setRange(0, 10000000);
    m_interval->setSuffix(tr(" μs"));
    m_interval->setSpecialValueText(tr("跟随 EtherCAT 周期"));
    m_interval->setSingleStep(500);
    form->addRow(tr("周期"), m_interval);
    m_priority = new QSpinBox(this);
    m_priority->setRange(0, 31);
    form->addRow(tr("优先级"), m_priority);
    detailLay->addLayout(form);

    detailLay->addWidget(new QLabel(tr("任务内程序（自上而下执行）"), this));
    m_pouList = new QListWidget(this);
    m_pouList->setUniformItemSizes(true);
    detailLay->addWidget(m_pouList, 1);
    auto* pouBtns = new QGridLayout;
    m_addPouBtn = new QPushButton(tr("添加程序…"), this);
    m_removePouBtn = new QPushButton(tr("移除选中"), this);
    m_upBtn = new QPushButton(tr("上移"), this);
    m_downBtn = new QPushButton(tr("下移"), this);
    pouBtns->addWidget(m_addPouBtn, 0, 0);
    pouBtns->addWidget(m_removePouBtn, 0, 1);
    pouBtns->addWidget(m_upBtn, 1, 0);
    pouBtns->addWidget(m_downBtn, 1, 1);
    detailLay->addLayout(pouBtns);

    auto* body = new QHBoxLayout;
    body->addLayout(leftLay, 1);
    body->addLayout(detailLay, 2);

    auto* hint = new QLabel(this);
    hint->setObjectName(QStringLiteral("hintLabel"));
    hint->setWordWrap(true);
    hint->setText(tr("周期 0 = 跟随 EtherCAT 周期；优先级仅用于展示排序。\n"
                     "梯形图主程序固定最先执行，不参与任务分配；未排入任何任务的程序追加在所有任务之后。"));

    m_validHint = new QLabel(this);
    m_validHint->setObjectName(QStringLiteral("hintLabel"));
    m_validHint->setWordWrap(true);

    auto* lay = new QVBoxLayout(this);
    lay->addLayout(body, 1);
    lay->addWidget(hint);
    lay->addWidget(m_validHint);

    if (!embedded) {
        m_validHint->hide();
        auto* buttons = new QDialogButtonBox(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        connect(buttons, &QDialogButtonBox::accepted, this, [this] {
            commitDetail();
            QString why;
            if (!Validate(&why)) {
                QMessageBox::warning(this, tr("任务配置"), why);
                return;
            }
            accept();
        });
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        lay->addWidget(buttons);
    }

    connect(m_taskList, &QListWidget::itemSelectionChanged,
            this, &TasksDialog::onTaskSelected);
    connect(addBtn, &QPushButton::clicked, this, &TasksDialog::addTask);
    connect(delBtn, &QPushButton::clicked, this, &TasksDialog::removeTask);
    connect(m_addPouBtn, &QPushButton::clicked, this, &TasksDialog::addPouToTask);
    connect(m_removePouBtn, &QPushButton::clicked,
            this, &TasksDialog::removePouFromTask);
    connect(m_upBtn, &QPushButton::clicked, this, [this] { movePou(-1); });
    connect(m_downBtn, &QPushButton::clicked, this, [this] { movePou(1); });
    connect(m_pouList, &QListWidget::itemSelectionChanged, this, [this] {
        const bool has = m_pouList->currentRow() >= 0;
        m_removePouBtn->setEnabled(has);
        m_upBtn->setEnabled(has && m_pouList->currentRow() > 0);
        m_downBtn->setEnabled(has && m_pouList->currentRow() < m_pouList->count() - 1);
    });

    // 页签模式：表单里的直接编辑也即时回写（不必先切换任务行）
    if (m_embedded) {
        connect(m_name, &QLineEdit::textChanged, this, [this] {
            commitDetail();
            notifyChanged();
        });
        connect(m_interval, &QSpinBox::valueChanged, this, [this] {
            commitDetail();
            notifyChanged();
        });
        connect(m_priority, &QSpinBox::valueChanged, this, [this] {
            commitDetail();
            notifyChanged();
        });
    }

    if (m_tasks.empty()) {
        m_tasks.push_back(ladderapp::TaskConfig{});
    }
    rebuildTaskList(0);
    if (!m_embedded)
        resize(820, 520);
    notifyChanged();
}

std::vector<ladderapp::TaskConfig> TasksDialog::Result() const
{
    return m_tasks;
}

void TasksDialog::SetPrograms(const std::vector<ladderapp::PouDoc>& pous)
{
    m_programs.clear();
    for (const auto& p : pous)
        if (p.kind == ladderapp::PouKind::Program)
            m_programs << QString::fromStdString(p.name);
}

void TasksDialog::Reload(const std::vector<ladderapp::TaskConfig>& tasks)
{
    m_tasks = tasks;
    if (m_tasks.empty())
        m_tasks.push_back(ladderapp::TaskConfig{});
    rebuildTaskList(0);
    notifyChanged();
}

bool TasksDialog::Validate(QString* why) const
{
    QStringList names;
    for (const auto& t : m_tasks) {
        const QString n = QString::fromStdString(t.name);
        if (n.isEmpty()) {
            if (why) *why = tr("存在未命名的任务，请填写任务名。");
            return false;
        }
        if (names.contains(n)) {
            if (why) *why = tr("任务名重复：%1").arg(n);
            return false;
        }
        names << n;
    }
    return true;
}

void TasksDialog::notifyChanged()
{
    if (!m_embedded || m_validHint == nullptr)
        return;
    QString why;
    if (!Validate(&why)) {
        m_validHint->setText(tr("⚠ %1").arg(why));
        m_validHint->setStyleSheet(QStringLiteral("color:#e06c6c;"));
    } else {
        m_validHint->setText(tr("编辑即时生效，保存工程时写入工程文件。"));
        m_validHint->setStyleSheet(QString());
    }
    emit changed();
}

QString TasksDialog::taskSummary(int idx) const
{
    const auto& t = m_tasks[idx];
    return tr("%1 · %2 · 优先级 %3 · %4 个程序")
        .arg(QString::fromStdString(t.name), IntervalText(t.intervalUs))
        .arg(t.priority)
        .arg(t.pous.size());
}

void TasksDialog::rebuildTaskList(int selectRow)
{
    m_loading = true;
    m_taskList->clear();
    for (int i = 0; i < int(m_tasks.size()); ++i)
        m_taskList->addItem(taskSummary(i));
    m_loading = false;
    if (selectRow >= m_taskList->count()) selectRow = m_taskList->count() - 1;
    if (m_taskList->count() > 0)
        m_taskList->setCurrentRow(selectRow < 0 ? 0 : selectRow);
    else
        onTaskSelected();
    notifyChanged();
}

void TasksDialog::onTaskSelected()
{
    commitDetail();
    loadDetail();
}

void TasksDialog::commitDetail()
{
    if (m_loading || m_currentRow < 0 || m_currentRow >= int(m_tasks.size())) return;
    auto& t = m_tasks[m_currentRow];
    t.name = m_name->text().trimmed().toStdString();
    t.intervalUs = m_interval->value();
    t.priority = m_priority->value();
    t.pous.clear();
    for (int i = 0; i < m_pouList->count(); ++i)
        t.pous.push_back(m_pouList->item(i)->text().toStdString());
    m_taskList->item(m_currentRow)->setText(taskSummary(m_currentRow));
    notifyChanged();
}

void TasksDialog::loadDetail()
{
    m_loading = true;
    const int row = m_taskList->currentRow();
    const bool has = row >= 0 && row < int(m_tasks.size());
    m_currentRow = has ? row : -1;
    m_name->setEnabled(has);
    m_interval->setEnabled(has);
    m_priority->setEnabled(has);
    m_pouList->setEnabled(has);
    m_addPouBtn->setEnabled(has);
    m_removePouBtn->setEnabled(false);
    m_upBtn->setEnabled(false);
    m_downBtn->setEnabled(false);
    if (!has) {
        m_name->clear();
        m_pouList->clear();
        m_loading = false;
        return;
    }
    const auto& t = m_tasks[row];
    m_name->setText(QString::fromStdString(t.name));
    m_interval->setValue(t.intervalUs);
    m_priority->setValue(t.priority);
    m_pouList->clear();
    for (const auto& p : t.pous)
        m_pouList->addItem(QString::fromStdString(p));
    m_loading = false;
}

QStringList TasksDialog::availablePrograms(const ladderapp::TaskConfig& t) const
{
    QStringList avail = m_programs;
    for (const auto& p : t.pous)
        avail.removeAll(QString::fromStdString(p));
    return avail;
}

void TasksDialog::addTask()
{
    commitDetail();
    ladderapp::TaskConfig t;
    // 生成不重名的 TaskN
    for (int n = 1;; ++n) {
        t.name = "Task" + std::to_string(n);
        bool dup = false;
        for (const auto& ex : m_tasks)
            if (ex.name == t.name) { dup = true; break; }
        if (!dup) break;
    }
    t.intervalUs = 0;
    t.priority = int(m_tasks.size());
    m_tasks.push_back(std::move(t));
    rebuildTaskList(int(m_tasks.size()) - 1);
}

void TasksDialog::removeTask()
{
    const int row = m_taskList->currentRow();
    if (row < 0 || row >= int(m_tasks.size())) return;
    m_tasks.erase(m_tasks.begin() + row);
    rebuildTaskList(row);
}

void TasksDialog::addPouToTask()
{
    const int row = m_taskList->currentRow();
    if (row < 0 || row >= int(m_tasks.size())) return;
    const QStringList avail = availablePrograms(m_tasks[row]);
    if (avail.isEmpty()) {
        QMessageBox::information(this, tr("任务配置"),
                                 tr("没有可添加的程序：全部 PROGRAM 已排入该任务。"));
        return;
    }
    QMenu menu(this);
    for (const QString& p : avail)
        menu.addAction(p, this, [this, row, p] {
            commitDetail();
            m_tasks[row].pous.push_back(p.toStdString());
            m_pouList->addItem(p);
            m_taskList->item(row)->setText(taskSummary(row));
            notifyChanged();
        });
    menu.exec(m_addPouBtn->mapToGlobal(m_addPouBtn->rect().bottomLeft()));
}

void TasksDialog::removePouFromTask()
{
    const int row = m_taskList->currentRow();
    if (row < 0 || row >= int(m_tasks.size())) return;
    const int pr = m_pouList->currentRow();
    if (pr < 0) return;
    delete m_pouList->takeItem(pr);
    commitDetail();  // 从 m_pouList 回写（已含删除效果）
}

void TasksDialog::movePou(int delta)
{
    const int row = m_taskList->currentRow();
    if (row < 0 || row >= int(m_tasks.size())) return;
    const int pr = m_pouList->currentRow();
    const int target = pr + delta;
    if (pr < 0 || target < 0 || target >= m_pouList->count()) return;
    QListWidgetItem* it = m_pouList->takeItem(pr);
    m_pouList->insertItem(target, it);
    m_pouList->setCurrentRow(target);
    commitDetail();
}
