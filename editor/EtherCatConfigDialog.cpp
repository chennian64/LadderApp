#include "EtherCatConfigDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include "EsiImportDialog.h"
#include "FramelessShell.h"
#include "MDialog.h"

namespace {

// 上移/下移：交换两行全部单元格内容
void MoveRow(QTableWidget* table, int row, int delta)
{
    const int other = row + delta;
    if (row < 0 || other < 0 || other >= table->rowCount())
        return;
    for (int c = 0; c < table->columnCount(); ++c) {
        QTableWidgetItem* a = table->takeItem(row, c);
        QTableWidgetItem* b = table->takeItem(other, c);
        table->setItem(row, c, b);
        table->setItem(other, c, a);
    }
}

QString TextOf(const QTableWidget* table, int row, int col)
{
    const QTableWidgetItem* it = table->item(row, col);
    return it ? it->text().trimmed() : QString();
}

} // namespace

EtherCatConfigDialog::EtherCatConfigDialog(const ladderapp::EtherCatConfig& cfg,
                                           const ladderapp::IoConfig& io,
                                           QWidget* parent, bool embedded)
    : QDialog(parent), m_embedded(embedded)
{
    if (!embedded) {
        setWindowTitle(tr("EtherCAT 与 I/O 组态"));
        setMinimumWidth(640);
    }
    auto* mainLayout = new QVBoxLayout(this);

    // 扫描周期
    auto* cycleRow = new QHBoxLayout;
    cycleRow->addWidget(new QLabel(tr("扫描周期 (μs)："), this));
    m_cycle = new QSpinBox(this);
    m_cycle->setRange(500, 100000);
    m_cycle->setValue(cfg.cycleUs > 0 ? cfg.cycleUs : 1000);
    cycleRow->addWidget(m_cycle);
    cycleRow->addStretch();
    mainLayout->addLayout(cycleRow);

    // 轴表
    mainLayout->addWidget(new QLabel(tr("轴配置"), this));
    m_axes = new QTableWidget(0, 7, this);
    m_axes->setHorizontalHeaderLabels({tr("名称"), tr("从站号"), tr("模式"),
                                       tr("回零方式"), tr("切换速度"),
                                       tr("回零速度"), tr("加速度")});
    m_axes->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_axes->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_axes->setSelectionMode(QAbstractItemView::SingleSelection);
    for (const auto& a : cfg.axes)
        addAxisRow(a);
    mainLayout->addWidget(m_axes);

    auto* axisBtns = new QHBoxLayout;
    auto addBtn = [this](QHBoxLayout* layout, const QString& text, auto slot) {
        auto* btn = new QPushButton(text, this);
        connect(btn, &QPushButton::clicked, this, slot);
        layout->addWidget(btn);
    };
    addBtn(axisBtns, tr("添加轴"), [this] { addAxisRow({}); });
    addBtn(axisBtns, tr("删除轴"), [this] {
        const int r = m_axes->currentRow();
        if (r >= 0)
            m_axes->removeRow(r);
    });
    addBtn(axisBtns, tr("上移"), [this] { MoveRow(m_axes, m_axes->currentRow(), -1); });
    addBtn(axisBtns, tr("下移"), [this] { MoveRow(m_axes, m_axes->currentRow(), +1); });
    axisBtns->addStretch();
    mainLayout->addLayout(axisBtns);

    // IO 位表
    mainLayout->addWidget(new QLabel(tr("IO 位映射"), this));
    m_bits = new QTableWidget(0, 5, this);
    m_bits->setHorizontalHeaderLabels(
        {tr("名称"), tr("从站号"), tr("通道号"), tr("位宽"), tr("方向")});
    m_bits->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_bits->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_bits->setSelectionMode(QAbstractItemView::SingleSelection);
    for (const auto& b : cfg.ioBits)
        addBitRow(b);
    mainLayout->addWidget(m_bits);
    for (const auto& d : cfg.esiDevices)
        addEsiItem(d);
    auto* bitBtns = new QHBoxLayout;
    addBtn(bitBtns, tr("添加 IO"), [this] { addBitRow({}); });
    addBtn(bitBtns, tr("删除 IO"), [this] {
        const int r = m_bits->currentRow();
        if (r >= 0)
            m_bits->removeRow(r);
    });
    bitBtns->addStretch();
    mainLayout->addLayout(bitBtns);

    // ESI 设备（从用户 ESI 文件导入的组态记录）
    mainLayout->addWidget(new QLabel(tr("ESI 设备（从 ESI 文件导入）"), this));
    m_esiList = new QListWidget(this);
    m_esiList->setMaximumHeight(90);
    mainLayout->addWidget(m_esiList);
    auto* esiBtns = new QHBoxLayout;
    addBtn(esiBtns, tr("载入 ESI 文件…"), [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("载入 ESI 文件"), QString(),
            tr("ESI 文件 (*.xml);;所有文件 (*)"));
        if (!path.isEmpty())
            LoadEsiFile(path, true);
    });
    addBtn(esiBtns, tr("移除选中"), [this] {
        const int r = m_esiList->currentRow();
        if (r >= 0) {
            delete m_esiList->takeItem(r);
            m_esiDevices.erase(m_esiDevices.begin() + r);
        }
    });
    esiBtns->addStretch();
    mainLayout->addLayout(esiBtns);

    // 过程映像的对面（工程 io 段）：模式 + 映像容量 + 通道表。这一栏改完，
    // ladderRuntime 装载同一份工程时用的就是它 —— 不是"另一套仿真参数"。
    mainLayout->addWidget(new QLabel(tr("过程映像 I/O（%I / %Q 的对面）"), this));
    auto* ioRow = new QHBoxLayout;
    ioRow->addWidget(new QLabel(tr("模式："), this));
    m_ioMode = new QComboBox(this);
    m_ioMode->addItem(tr("virtual（虚拟通道顶替现场总线）"), "virtual");
    m_ioMode->addItem(tr("ethercat（经主站打到从站）"), "ethercat");
    m_ioMode->addItem(tr("off（不接板，映像只在程序内自洽）"), "off");
    for (int i = 0; i < m_ioMode->count(); ++i) {
        if (m_ioMode->itemData(i).toString() == QString::fromStdString(io.mode)) {
            m_ioMode->setCurrentIndex(i);
            break;
        }
    }
    ioRow->addWidget(m_ioMode);
    ioRow->addWidget(new QLabel(tr("输入映像字节："), this));
    m_ioInBytes = new QSpinBox(this);
    m_ioInBytes->setRange(0, ladderapp::IoConfig::kBytesMax);
    m_ioInBytes->setValue(io.inputBytes);
    ioRow->addWidget(m_ioInBytes);
    ioRow->addWidget(new QLabel(tr("输出映像字节："), this));
    m_ioOutBytes = new QSpinBox(this);
    m_ioOutBytes->setRange(0, ladderapp::IoConfig::kBytesMax);
    m_ioOutBytes->setValue(io.outputBytes);
    ioRow->addWidget(m_ioOutBytes);
    ioRow->addStretch();
    mainLayout->addLayout(ioRow);

    m_ioMap = new QTableWidget(0, 5, this);
    m_ioMap->setHorizontalHeaderLabels({tr("方向"), tr("从站号"), tr("从站起始字节"),
                                        tr("映像起始字节"), tr("字节数")});
    m_ioMap->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_ioMap->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_ioMap->setSelectionMode(QAbstractItemView::SingleSelection);
    for (const auto& e : io.map)
        addIoMapRow(e);
    mainLayout->addWidget(m_ioMap);
    auto* mapBtns = new QHBoxLayout;
    addBtn(mapBtns, tr("添加映射"), [this] { addIoMapRow({}); });
    addBtn(mapBtns, tr("删除映射"), [this] {
        const int r = m_ioMap->currentRow();
        if (r >= 0)
            m_ioMap->removeRow(r);
    });
    addBtn(mapBtns, tr("清空（用直线 1:1）"), [this] { m_ioMap->setRowCount(0); });
    mapBtns->addStretch();
    mainLayout->addLayout(mapBtns);
    mainLayout->addWidget(new QLabel(
        tr("表留空 = 直线 1:1（映像第 n 字节 ↔ 0 号从站第 n 字节）；写了表就以表为准，"
           "没覆盖到的映像字节读作 0、写出丢弃。位号 = 字节*8 + 位（LSB 在前）。"),
        this));

    if (embedded) {
        // 页签模式：无确定/取消；"应用到工程"立即生效，保存/检查前主窗口也会自动应用
        auto* hint = new QLabel(
            tr("页签内编辑立即记录；点\"应用到工程\"立即生效，"
               "保存工程 / 运行检查前也会自动应用。"),
            this);
        hint->setObjectName(QStringLiteral("hintLabel"));
        hint->setWordWrap(true);
        mainLayout->addWidget(hint);
        auto* applyRow = new QHBoxLayout;
        auto* applyBtn = new QPushButton(tr("应用到工程"), this);
        connect(applyBtn, &QPushButton::clicked, this, [this, hint] {
            QString why;
            if (!Validate(&why)) {
                hint->setText(tr("⚠ %1").arg(why));
                hint->setStyleSheet(QStringLiteral("color:#e06c6c;"));
                return;
            }
            hint->setText(tr("页签内编辑立即记录；点\"应用到工程\"立即生效，"
                             "保存工程 / 运行检查前也会自动应用。"));
            hint->setStyleSheet(QString());
            emit applyRequested();
        });
        applyRow->addWidget(applyBtn);
        applyRow->addStretch();
        mainLayout->addLayout(applyRow);
        // 变更检测：表格/下拉/微调的编辑统一用指纹轮询捕获（含增删行/ESI 导入）
        m_lastFp = Fingerprint();
        auto* timer = new QTimer(this);
        timer->setInterval(400);
        connect(timer, &QTimer::timeout, this, [this] {
            if (!isVisible()) return;
            const QString fp = Fingerprint();
            if (fp != m_lastFp) {
                m_lastFp = fp;
                emit changed();
            }
        });
        timer->start();
    } else {
        auto* buttons = new QDialogButtonBox(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        buttons->button(QDialogButtonBox::Ok)->setText(tr("确定"));
        buttons->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
        connect(buttons, &QDialogButtonBox::accepted, this, [this] {
            QString why;
            if (!Validate(&why)) {
                QMessageBox::warning(this, tr("EtherCAT 配置"), why);
                return;
            }
            accept();
        });
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        mainLayout->addWidget(buttons);

        // 无边框壳：统一由 MDialog 补装同款标题栏（仅关闭按钮）
        MDialog::ApplyChrome(this);
    }
}

// 表格数值列校验：写了就要是合法整数（空 = 用默认值，不是错误）
bool EtherCatConfigDialog::Validate(QString* why) const
{
    auto checkInt = [why](const QString& s, const QString& what) {
        if (s.isEmpty())
            return true;
        bool ok = false;
        s.toLongLong(&ok);
        if (ok)
            return true;
        if (why)
            *why = EtherCatConfigDialog::tr("%1 不是合法整数：'%2'").arg(what, s);
        return false;
    };
    for (int r = 0; r < m_axes->rowCount(); ++r) {
        const QString row = tr("轴表第 %1 行").arg(r + 1);
        for (int c = 1; c <= 6; ++c)
            if (!checkInt(TextOf(m_axes, r, c), tr("%1第 %2 列").arg(row).arg(c + 1)))
                return false;
    }
    for (int r = 0; r < m_bits->rowCount(); ++r) {
        const QString row = tr("IO 位表第 %1 行").arg(r + 1);
        if (!checkInt(TextOf(m_bits, r, 1), tr("%1从站号").arg(row)) ||
            !checkInt(TextOf(m_bits, r, 2), tr("%1通道号").arg(row)) ||
            !checkInt(TextOf(m_bits, r, 3), tr("%1位宽").arg(row)))
            return false;
        const int bits = TextOf(m_bits, r, 3).isEmpty()
                             ? 1
                             : TextOf(m_bits, r, 3).toInt();
        // 1..32：非标准宽度（12/24 这类）由运行期取整到 1/2/4 字节档位；上限 32 是
        // 因为 IEC 直接地址没有 8 字节这一档，原先这里放行 64 而装载侧只认 ≤32，
        // 于是"填了 64 的工程存完再也打不开"。
        if (bits < 1 || bits > 32) {
            if (why)
                *why = tr("%1位宽只能是 1..32（当前 %2）").arg(row).arg(bits);
            return false;
        }
    }
    for (int r = 0; r < m_ioMap->rowCount(); ++r) {
        const QString row = tr("映射表第 %1 行").arg(r + 1);
        for (int c = 1; c <= 4; ++c)
            if (!checkInt(TextOf(m_ioMap, r, c), tr("%1第 %2 列").arg(row).arg(c + 1)))
                return false;
    }
    return true;
}

QString EtherCatConfigDialog::Fingerprint() const
{
    const ladderapp::EtherCatConfig cfg = result();
    const ladderapp::IoConfig io = ioResult();
    QString s = QString::number(cfg.cycleUs);
    for (const auto& a : cfg.axes)
        s += QStringLiteral("|A%1,%2,%3,%4,%5,%6,%7")
                 .arg(QString::fromStdString(a.name))
                 .arg(a.slave)
                 .arg(a.mode)
                 .arg(a.home.method)
                 .arg(a.home.speedSwitch)
                 .arg(a.home.speedZero)
                 .arg(a.home.acc);
    for (const auto& b : cfg.ioBits)
        s += QStringLiteral("|B%1,%2,%3,%4,%5")
                 .arg(QString::fromStdString(b.name))
                 .arg(b.slave)
                 .arg(b.idx)
                 .arg(b.bits)
                 .arg(b.input ? 1 : 0);
    for (const auto& d : cfg.esiDevices)
        s += QStringLiteral("|E%1,%2,%3,%4")
                 .arg(d.slave)
                 .arg(QString::fromStdString(d.name))
                 .arg(QString::fromStdString(d.type))
                 .arg(QString::fromStdString(d.file));
    s += QStringLiteral("|M%1,%2,%3")
             .arg(QString::fromStdString(io.mode))
             .arg(io.inputBytes)
             .arg(io.outputBytes);
    for (const auto& e : io.map)
        s += QStringLiteral("|C%1,%2,%3,%4,%5")
                 .arg(e.input ? 1 : 0)
                 .arg(e.slave)
                 .arg(e.slaveByte)
                 .arg(e.imageByte)
                 .arg(e.count);
    return s;
}

void EtherCatConfigDialog::addAxisRow(const ladderapp::AxisConfig& a)
{
    const int r = m_axes->rowCount();
    m_axes->insertRow(r);
    m_axes->setItem(r, 0, new QTableWidgetItem(QString::fromStdString(a.name)));
    m_axes->setItem(r, 1, new QTableWidgetItem(QString::number(a.slave)));
    m_axes->setItem(r, 2, new QTableWidgetItem(QString::number(a.mode)));
    m_axes->setItem(r, 3, new QTableWidgetItem(QString::number(a.home.method)));
    m_axes->setItem(r, 4, new QTableWidgetItem(QString::number(a.home.speedSwitch)));
    m_axes->setItem(r, 5, new QTableWidgetItem(QString::number(a.home.speedZero)));
    m_axes->setItem(r, 6, new QTableWidgetItem(QString::number(a.home.acc)));
}

void EtherCatConfigDialog::addBitRow(const ladderapp::IoBitConfig& b)
{
    const int r = m_bits->rowCount();
    m_bits->insertRow(r);
    m_bits->setItem(r, 0, new QTableWidgetItem(QString::fromStdString(b.name)));
    m_bits->setItem(r, 1, new QTableWidgetItem(QString::number(b.slave)));
    m_bits->setItem(r, 2, new QTableWidgetItem(QString::number(b.idx)));
    m_bits->setItem(r, 3, new QTableWidgetItem(QString::number(b.bits)));
    auto* dir = new QComboBox(m_bits);
    dir->addItem(tr("输入 (in)"), "in");
    dir->addItem(tr("输出 (out)"), "out");
    dir->setCurrentIndex(b.input ? 0 : 1);
    m_bits->setCellWidget(r, 4, dir);
}

void EtherCatConfigDialog::addIoMapRow(const ladderapp::IoMapEntry& e)
{
    const int r = m_ioMap->rowCount();
    m_ioMap->insertRow(r);
    auto* dir = new QComboBox(m_ioMap);
    dir->addItem(tr("输入 (in)"), "in");
    dir->addItem(tr("输出 (out)"), "out");
    dir->setCurrentIndex(e.input ? 0 : 1);
    m_ioMap->setCellWidget(r, 0, dir);
    m_ioMap->setItem(r, 1, new QTableWidgetItem(QString::number(e.slave)));
    m_ioMap->setItem(r, 2, new QTableWidgetItem(QString::number(e.slaveByte)));
    m_ioMap->setItem(r, 3, new QTableWidgetItem(QString::number(e.imageByte)));
    m_ioMap->setItem(r, 4, new QTableWidgetItem(QString::number(e.count)));
}

void EtherCatConfigDialog::addEsiItem(const ladderapp::EsiDeviceRef& d)
{
    m_esiList->addItem(tr("从站 %1：%2（%3）")
                           .arg(d.slave)
                           .arg(QString::fromStdString(d.name.empty() ? d.type : d.name))
                           .arg(QDir::toNativeSeparators(
                               QString::fromStdString(d.file))));
    m_esiDevices.push_back(d);
}

bool EtherCatConfigDialog::LoadEsiFile(const QString& path, bool interactive)
{
    if (interactive) {
        EsiImportDialog dlg(path, this);
        if (MDialog::Exec(&dlg) != QDialog::Accepted)
            return false;
        for (const auto& b : dlg.SelectedBits())
            addBitRow(b);
        addEsiItem(dlg.DeviceRef());
        return true;
    }
    // 非交互：解析后导入首个设备全部条目（自动化/截图用）
    EsiImportDialog dlg(path, this);
    std::vector<ladderapp::IoBitConfig> bits;
    ladderapp::EsiDeviceRef ref;
    QString err;
    if (!dlg.ImportAll(0, 1, &bits, &ref, &err)) {
        QMessageBox::warning(this, tr("载入 ESI"),
                             err.isEmpty() ? tr("ESI 导入失败") : err);
        return false;
    }
    for (auto& b : bits)
        addBitRow(b);
    addEsiItem(ref);
    return true;
}

ladderapp::EtherCatConfig EtherCatConfigDialog::result() const
{
    ladderapp::EtherCatConfig out;
    out.cycleUs = m_cycle->value();

    auto toInt = [](const QString& text, int def) {
        bool ok = false;
        const int v = text.toInt(&ok);
        return ok ? v : def;
    };

    for (int r = 0; r < m_axes->rowCount(); ++r) {
        ladderapp::AxisConfig a;
        a.name = TextOf(m_axes, r, 0).toStdString();
        if (a.name.empty())
            continue;
        a.slave = toInt(TextOf(m_axes, r, 1), 1);
        a.mode = toInt(TextOf(m_axes, r, 2), 1);
        a.home.method = toInt(TextOf(m_axes, r, 3), 1);
        a.home.speedSwitch = toInt(TextOf(m_axes, r, 4), 1000);
        a.home.speedZero = toInt(TextOf(m_axes, r, 5), 100);
        a.home.acc = toInt(TextOf(m_axes, r, 6), 1000);
        out.axes.push_back(std::move(a));
    }
    for (int r = 0; r < m_bits->rowCount(); ++r) {
        ladderapp::IoBitConfig b;
        b.name = TextOf(m_bits, r, 0).toStdString();
        if (b.name.empty())
            continue;
        b.slave = toInt(TextOf(m_bits, r, 1), 0);
        b.idx = toInt(TextOf(m_bits, r, 2), 0);
        b.bits = toInt(TextOf(m_bits, r, 3), 1);
        if (b.bits < 1) b.bits = 1;         // 非法位宽回落成位通道
        if (b.bits > 32) b.bits = 32;       // 与 Validate() 同口径：过程映像没有 8 字节档
        if (auto* dir = qobject_cast<QComboBox*>(m_bits->cellWidget(r, 4)))
            b.input = (dir->currentData().toString() == "in");
        out.ioBits.push_back(std::move(b));
    }
    out.esiDevices = m_esiDevices;
    return out;
}

ladderapp::IoConfig EtherCatConfigDialog::ioResult() const
{
    ladderapp::IoConfig out;
    const QByteArray mode = m_ioMode->currentData().toString().toUtf8();
    if (!mode.isEmpty())
        out.mode = std::string(mode.constData(), mode.size());
    out.inputBytes = m_ioInBytes->value();
    out.outputBytes = m_ioOutBytes->value();

    auto toInt = [](const QString& text, int def) {
        bool ok = false;
        const int v = text.toInt(&ok);
        return ok ? v : def;
    };
    for (int r = 0; r < m_ioMap->rowCount(); ++r) {
        // 整行都空着是"顺手留的空行"，不是映射；但只要写了任何一个格子，就按写了算，
        // 空格按默认值填 —— 由调用侧的装载期校验判它合不合法，不在这里悄悄丢行
        const QStringList cells{TextOf(m_ioMap, r, 1), TextOf(m_ioMap, r, 2),
                                TextOf(m_ioMap, r, 3), TextOf(m_ioMap, r, 4)};
        bool any = false;
        for (const QString& c : cells)
            if (!c.isEmpty()) any = true;
        if (!any) continue;
        ladderapp::IoMapEntry e;
        if (auto* dir = qobject_cast<QComboBox*>(m_ioMap->cellWidget(r, 0)))
            e.input = dir->currentData().toString() != "out";
        e.slave = toInt(cells[0], 0);
        e.slaveByte = toInt(cells[1], 0);
        e.imageByte = toInt(cells[2], 0);
        e.count = toInt(cells[3], 1);
        out.map.push_back(e);
    }
    return out;
}
