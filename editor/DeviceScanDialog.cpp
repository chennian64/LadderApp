#include "DeviceScanDialog.h"

#include <QCloseEvent>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include <utility>

#include "ladderapp/common/DeviceProtocol.hpp"

DeviceScanDialog::DeviceScanDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("扫描设备"));
    m_scanner = new DeviceScanner(this);

    auto* form = new QFormLayout;
    const QString first = DeviceScanner::SuggestedRangeStart();
    quint32 start = 0;
    quint32 unused = 0;
    QString err;
    DeviceScanner::ParseRange(first, start, unused, &err);
    m_first = new QLineEdit(first, this);
    m_first->setObjectName(QStringLiteral("scanFirst"));
    m_last = new QLineEdit(DeviceScanner::AddressText((start & 0xFFFFFF00u) | 254u), this);
    m_last->setObjectName(QStringLiteral("scanLast"));
    form->addRow(tr("起始地址"), m_first);
    form->addRow(tr("结束地址"), m_last);
    m_port = new QSpinBox(this);
    m_port->setObjectName(QStringLiteral("scanPort"));
    m_port->setRange(1, 65535);
    m_port->setValue(ladderapp::proto::kDefaultPort);
    form->addRow(tr("端口"), m_port);
    m_timeout = new QSpinBox(this);
    m_timeout->setObjectName(QStringLiteral("scanTimeout"));
    m_timeout->setRange(50, 5000);
    m_timeout->setSingleStep(50);
    m_timeout->setValue(300);
    m_timeout->setSuffix(tr(" ms"));
    form->addRow(tr("单个地址超时"), m_timeout);

    m_table = new QTableWidget(0, 5, this);
    m_table->setObjectName(QStringLiteral("scanResults"));
    m_table->setHorizontalHeaderLabels(
        {tr("地址"), tr("产品"), tr("型号"), tr("固件"), tr("序列号")});
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);

    m_progress = new QProgressBar(this);
    m_progress->setObjectName(QStringLiteral("scanProgress"));
    m_progress->setRange(0, 1);
    m_progress->setValue(0);
    m_status = new QLabel(tr("扫描只做一件事：逐个地址连上去问一句「你是谁」"
                             "（LA1 Hello），不回话的地址就是没找到。"),
                          this);
    m_status->setObjectName(QStringLiteral("hintLabel"));
    m_status->setWordWrap(true);

    m_start = new QPushButton(tr("开始扫描"), this);
    m_start->setObjectName(QStringLiteral("scanStart"));
    m_stop = new QPushButton(tr("停止"), this);
    m_stop->setObjectName(QStringLiteral("scanStop"));
    m_stop->setEnabled(false);
    m_use = new QPushButton(tr("用作连接地址"), this);
    m_use->setObjectName(QStringLiteral("scanUseAddress"));
    m_use->setEnabled(false);
    m_add = new QPushButton(tr("加为设备"), this);
    m_add->setObjectName(QStringLiteral("scanAddDevice"));
    m_add->setEnabled(false);
    auto* close = new QPushButton(tr("关闭"), this);
    auto* row = new QHBoxLayout;
    row->addWidget(m_start);
    row->addWidget(m_stop);
    row->addStretch(1);
    row->addWidget(m_use);
    row->addWidget(m_add);
    row->addWidget(close);

    auto* lay = new QVBoxLayout(this);
    lay->addLayout(form);
    lay->addWidget(m_table, 1);
    lay->addWidget(m_progress);
    lay->addWidget(m_status);
    lay->addLayout(row);
    resize(720, 420);

    connect(m_start, &QPushButton::clicked, this, &DeviceScanDialog::startScan);
    connect(m_stop, &QPushButton::clicked, this, &DeviceScanDialog::stopScan);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_table, &QTableWidget::itemSelectionChanged, this,
            &DeviceScanDialog::updateActions);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int, int) {
        if (selectedResult(nullptr)) {
            m_useAddress = true;
            accept();
        }
    });
    connect(m_use, &QPushButton::clicked, this, [this] {
        if (!selectedResult(&m_selected)) return;
        m_useAddress = true;
        accept();
    });
    connect(m_add, &QPushButton::clicked, this, [this] {
        if (!selectedResult(&m_selected)) return;
        m_addDevice = true;
        accept();
    });

    connect(m_scanner, &DeviceScanner::Found, this, &DeviceScanDialog::addResult);
    connect(m_scanner, &DeviceScanner::Progress, this, [this](int done, int total) {
        m_progress->setMaximum(total);
        m_progress->setValue(done);
    });
    connect(m_scanner, &DeviceScanner::Finished, this,
            [this](int found, int total, bool cancelled) {
                m_start->setEnabled(true);
                m_stop->setEnabled(false);
                m_status->setText(cancelled
                                      ? tr("已停止：扫过的 %1 个地址里找到 %2 台")
                                            .arg(total)
                                            .arg(found)
                                      : tr("扫描完成：%1 个地址里找到 %2 台").arg(total).arg(found));
            });
}

DeviceScanDialog::~DeviceScanDialog() = default;

void DeviceScanDialog::SetDefaultPort(int port)
{
    if (port > 0) m_port->setValue(port);
}

void DeviceScanDialog::startScan()
{
    if (m_scanner->IsRunning()) return;
    quint32 first = 0;
    quint32 last = 0;
    QString err;
    if (!DeviceScanner::ParseAddress(m_first->text(), first) ||
        !DeviceScanner::ParseAddress(m_last->text(), last)) {
        // The two boxes can also be read as one range ("first" may hold
        // "192.168.1.1-192.168.1.254"), so accept that shape too instead of refusing
        // with "not an IPv4 address".
        if (!DeviceScanner::ParseRange(m_first->text() + QLatin1Char('-') +
                                           m_last->text(),
                                       first, last, &err)) {
            m_status->setText(err);
            return;
        }
    }
    if (first > last) std::swap(first, last);
    if (last - first + 1 > quint32(DeviceScanner::kMaxHosts)) {
        m_status->setText(tr("一次最多扫 %1 个地址：把范围改小一点")
                              .arg(DeviceScanner::kMaxHosts));
        return;
    }
    m_table->setRowCount(0);
    m_progress->setMaximum(int(last - first + 1));
    m_progress->setValue(0);
    m_start->setEnabled(false);
    m_stop->setEnabled(true);
    m_status->setText(tr("正在扫描 %1 个地址…")
                          .arg(quint32(last - first + 1)));
    if (!m_scanner->Start(DeviceScanner::AddressText(first),
                          DeviceScanner::AddressText(last),
                          quint16(m_port->value()), m_timeout->value())) {
        m_status->setText(tr("扫不了：地址范围或端口不合法"));
        m_start->setEnabled(true);
        m_stop->setEnabled(false);
    }
}

void DeviceScanDialog::stopScan()
{
    m_scanner->Cancel();
    m_status->setText(tr("正在停止（等在途的探测超时）…"));
}

void DeviceScanDialog::addResult(const DeviceScanner::Result& r)
{
    const int row = m_table->rowCount();
    m_table->insertRow(row);
    auto* addr = new QTableWidgetItem(
        QStringLiteral("%1:%2").arg(r.host).arg(r.port));
    // The host is the value the host window needs; keep it on the item instead of
    // parsing the "host:port" text back (an IPv4 string with a colon is not a value
    // to re-parse).
    addr->setData(Qt::UserRole, r.host);
    addr->setData(Qt::UserRole + 1, int(r.port));
    m_table->setItem(row, 0, addr);
    m_table->setItem(row, 1, new QTableWidgetItem(r.product));
    m_table->setItem(row, 2, new QTableWidgetItem(r.model));
    m_table->setItem(row, 3, new QTableWidgetItem(r.firmware));
    m_table->setItem(row, 4, new QTableWidgetItem(r.serial));
}

bool DeviceScanDialog::selectedResult(DeviceScanner::Result* out) const
{
    const QList<QTableWidgetItem*> items = m_table->selectedItems();
    if (items.isEmpty()) return false;
    const int row = items.first()->row();
    QTableWidgetItem* addr = m_table->item(row, 0);
    if (addr == nullptr) return false;
    DeviceScanner::Result r;
    r.host = addr->data(Qt::UserRole).toString();
    r.port = quint16(addr->data(Qt::UserRole + 1).toInt());
    if (r.host.isEmpty()) return false;
    if (out != nullptr) *out = r;
    return true;
}

void DeviceScanDialog::updateActions()
{
    const bool has = selectedResult(nullptr);
    m_use->setEnabled(has);
    m_add->setEnabled(has);
}

void DeviceScanDialog::closeEvent(QCloseEvent* e)
{
    m_scanner->Cancel();
    QDialog::closeEvent(e);
}
