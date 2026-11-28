#include "DeviceRepositoryDialog.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStringList>
#include <QTableWidget>
#include <QVBoxLayout>

#include "ladderapp/common/DeviceRepository.hpp"

DeviceRepositoryDialog::DeviceRepositoryDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("设备存储库"));
    resize(760, 420);

    auto* hint = new QLabel(
        tr("项目里的设备只保存类型 id；名称、厂商、版本从这里取。"
           "内置类型不能卸载；安装是把 .lddev 复制进存储库目录，原文件可以删。"),
        this);
    hint->setWordWrap(true);
    hint->setObjectName(QStringLiteral("hintLabel"));

    m_dir = new QLabel(this);
    m_dir->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_dir->setObjectName(QStringLiteral("repoDir"));

    m_table = new QTableWidget(0, 6, this);
    m_table->setObjectName(QStringLiteral("repoTable"));
    m_table->setHorizontalHeaderLabels(
        {tr("名称"), tr("厂商"), tr("版本"), tr("类型 id"), tr("来源"), tr("参数与映像")});
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, [this] {
        const auto rows = m_table->selectionModel()->selectedRows();
        const bool builtin =
            !rows.isEmpty() && m_table->item(rows.front().row(), 4) != nullptr &&
            m_table->item(rows.front().row(), 4)->data(Qt::UserRole).toBool();
        if (m_uninstall != nullptr) m_uninstall->setEnabled(!rows.isEmpty() && !builtin);
    });

    auto* installBtn = new QPushButton(tr("安装描述…"), this);
    installBtn->setObjectName(QStringLiteral("repoInstall"));
    m_uninstall = new QPushButton(tr("卸载"), this);
    m_uninstall->setObjectName(QStringLiteral("repoUninstall"));
    m_uninstall->setEnabled(false);
    connect(installBtn, &QPushButton::clicked, this, &DeviceRepositoryDialog::install);
    connect(m_uninstall, &QPushButton::clicked, this, &DeviceRepositoryDialog::uninstall);

    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    m_status->setObjectName(QStringLiteral("repoStatus"));

    auto* buttons = new QHBoxLayout;
    buttons->addWidget(installBtn);
    buttons->addWidget(m_uninstall);
    buttons->addStretch();
    auto* box = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    buttons->addWidget(box);

    auto* lay = new QVBoxLayout(this);
    lay->addWidget(hint);
    lay->addWidget(m_dir);
    lay->addWidget(m_table, 1);
    lay->addWidget(m_status);
    lay->addLayout(buttons);

    reload();
}

void DeviceRepositoryDialog::reload()
{
    const std::vector<std::string> errors = ladderapp::RefreshDeviceTypes();
    const auto& types = ladderapp::DeviceTypes();

    m_table->setRowCount(static_cast<int>(types.size()));
    for (int r = 0; r < static_cast<int>(types.size()); ++r) {
        const auto& t = types[static_cast<size_t>(r)];
        m_table->setItem(r, 0, new QTableWidgetItem(QString::fromStdString(t.label)));
        m_table->setItem(r, 1, new QTableWidgetItem(QString::fromStdString(t.vendor)));
        m_table->setItem(r, 2, new QTableWidgetItem(QString::fromStdString(t.version)));
        m_table->setItem(r, 3, new QTableWidgetItem(QString::fromStdString(t.id)));
        auto* source = new QTableWidgetItem(t.builtin ? tr("内置") : tr("已安装"));
        // The built-in flag travels with the cell instead of being re-derived from the
        // text (the text is translated; the anchor is not).
        source->setData(Qt::UserRole, t.builtin);
        m_table->setItem(r, 4, source);
        // What the description declares beyond its identity: the property page renders
        // exactly these parameters, and the image limits are what a device replacement
        // checks. Showing the count here keeps "installed but declares nothing" visible.
        QStringList bits;
        if (!t.params.empty())
            bits << tr("%1 个参数").arg(static_cast<int>(t.params.size()));
        if (t.inputBytes > 0 || t.outputBytes > 0)
            bits << tr("映像 %1/%2 B").arg(t.inputBytes).arg(t.outputBytes);
        auto* extra = new QTableWidgetItem(bits.isEmpty() ? tr("—") : bits.join(QStringLiteral(" · ")));
        if (!t.params.empty()) {
            QStringList keys;
            for (const auto& p : t.params)
                keys << QString::fromStdString(p.key + " (" +
                                               ladderapp::DeviceParamTypeName(p.type) + ")");
            extra->setToolTip(keys.join(QStringLiteral("\n")));
        }
        m_table->setItem(r, 5, extra);
    }
    m_dir->setText(tr("存储库目录：%1")
                       .arg(QDir::toNativeSeparators(QString::fromStdString(
                           ladderapp::DeviceRepositoryDir()))));

    int installed = 0;
    for (const auto& t : types)
        if (!t.builtin) ++installed;
    QString status = tr("内置 %1 个 · 已安装 %2 个")
                         .arg(static_cast<int>(types.size()) - installed)
                         .arg(installed);
    if (!errors.empty()) {
        QStringList lines;
        for (const auto& e : errors) lines << QString::fromStdString(e);
        setStatus(status + tr("。有 %1 个文件没能读入：\n%2")
                               .arg(static_cast<int>(errors.size()))
                               .arg(lines.join(QStringLiteral("\n"))),
                  true);
    } else {
        setStatus(status, false);
    }
}

void DeviceRepositoryDialog::install()
{
    const QString file = QFileDialog::getOpenFileName(
        this, tr("安装设备描述"), QString(),
        tr("设备描述 (*.lddev);;所有文件 (*)"));
    if (file.isEmpty()) return;
    std::string err;
    if (!ladderapp::InstallDeviceDescription(file.toStdString(), err)) {
        QMessageBox::warning(this, tr("安装设备描述"),
                             tr("没装上：%1").arg(QString::fromStdString(err)));
        return;
    }
    m_changed = true;
    reload();
}

void DeviceRepositoryDialog::uninstall()
{
    const auto rows = m_table->selectionModel()->selectedRows();
    if (rows.isEmpty()) return;
    const int row = rows.front().row();
    const QString id = m_table->item(row, 3) != nullptr ? m_table->item(row, 3)->text()
                                                        : QString();
    if (id.isEmpty()) return;
    if (QMessageBox::question(
            this, tr("卸载设备描述"),
            tr("从存储库删除「%1」？\n已保存的工程如果还引用它，将无法打开"
               "（重新安装同一个描述即可）。")
                .arg(id)) != QMessageBox::Yes) {
        return;
    }
    std::string err;
    if (!ladderapp::UninstallDeviceDescription(id.toStdString(), err)) {
        QMessageBox::warning(this, tr("卸载设备描述"),
                             tr("没卸掉：%1").arg(QString::fromStdString(err)));
        return;
    }
    m_changed = true;
    reload();
}

void DeviceRepositoryDialog::setStatus(const QString& text, bool error)
{
    m_status->setText(text);
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    m_status->setStyleSheet(error ? QString::fromLatin1(dark ? "color:#f28b82;" : "color:#b00020;")
                                  : QString());
}
