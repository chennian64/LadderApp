#include "EsiImportDialog.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>
#include <QXmlStreamReader>

#include "FramelessShell.h"
#include "MDialog.h"

namespace {

// ESI 数值：'#x'/'0x' 十六进制或十进制（ETG.2000 惯例 #x04083052）
int ParseEsiNumber(const QString& s, bool* ok = nullptr)
{
    const QString t = s.trimmed();
    if (t.startsWith(QStringLiteral("#x"), Qt::CaseInsensitive) ||
        t.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive)) {
        return t.mid(2).toInt(ok, 16);
    }
    return t.toInt(ok, 10);
}

const QRegularExpression& IdentRegex()
{
    static const QRegularExpression re(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
    return re;
}

} // namespace

QString EsiImportDialog::SanitizeIdent(const QString& raw)
{
    QString out;
    out.reserve(raw.size());
    for (const QChar c : raw) {
        if (c.isLetterOrNumber() || c == '_')
            out += c;
        else if (!out.endsWith('_') && !out.isEmpty())
            out += '_';  // 压缩连续非法字符
    }
    if (out.isEmpty())
        return QStringLiteral("Var");
    if (out.at(0).isDigit())
        out.prepend('_');
    return out;
}

EsiParseResult EsiImportDialog::ParseEsiXml(const QString& text)
{
    EsiParseResult out;
    QXmlStreamReader xs(text);

    bool inDevices = false;
    EsiDevice* dev = nullptr;
    EsiEntry curEntry;
    bool inPdo = false, curPdoInput = false, havePdoIndex = false;
    bool inEntry = false;
    // 每个方向独立的位偏移累加器：[0]=输出(RxPdo)，[1]=输入(TxPdo)
    int dirOffset[2] = {0, 0};

    while (!xs.atEnd() && !xs.hasError()) {
        const auto type = xs.readNext();
        if (type == QXmlStreamReader::StartElement) {
            const QString name = xs.name().toString();
            if (name == QLatin1String("EtherCATInfo"))
                continue;
            if (name == QLatin1String("Devices")) { inDevices = true; continue; }

            if (inDevices && name == QLatin1String("Device")) {
                out.devices.emplace_back();
                dev = &out.devices.back();
                continue;
            }
            if (dev != nullptr && name == QLatin1String("Type")) {
                // 属性须在 readElementText 消费元素之前读取
                const QStringView pc =
                    xs.attributes().value(QStringLiteral("ProductCode"));
                dev->type = xs.readElementText().trimmed();
                if (!pc.isEmpty()) {
                    bool ok = false;
                    dev->productCode = static_cast<unsigned>(ParseEsiNumber(pc.toString(), &ok));
                    if (!ok) dev->productCode = 0;
                }
                continue;
            }
            // Name：设备名（不在 PDO/Entry 内时）
            if (dev != nullptr && name == QLatin1String("Name") && !inPdo && !inEntry) {
                dev->name = xs.readElementText().trimmed();
                continue;
            }
            if (dev != nullptr &&
                (name == QLatin1String("RxPdo") || name == QLatin1String("TxPdo"))) {
                inPdo = true;
                curPdoInput = (name == QLatin1String("TxPdo"));
                havePdoIndex = false;
                continue;
            }
            if (inPdo && name == QLatin1String("Entry")) {
                inEntry = true;
                curEntry = EsiEntry{};
                curEntry.input = curPdoInput;
                continue;
            }
            if (inEntry && name == QLatin1String("Index")) {
                bool ok = false;
                curEntry.objIndex = ParseEsiNumber(xs.readElementText(), &ok);
                continue;
            }
            if (inEntry && name == QLatin1String("SubIndex")) {
                bool ok = false;
                curEntry.subIndex = ParseEsiNumber(xs.readElementText(), &ok);
                continue;
            }
            if (inEntry && name == QLatin1String("BitLen")) {
                bool ok = false;
                curEntry.bitLen = ParseEsiNumber(xs.readElementText(), &ok);
                continue;
            }
            if (inPdo && name == QLatin1String("Index") && !havePdoIndex) {
                bool ok = false;
                curEntry.pdoIndex = ParseEsiNumber(xs.readElementText(), &ok);
                havePdoIndex = ok;
                continue;
            }
            // Entry / PDO 内的 Name 在对应分支末尾统一取文本
            if ((inEntry || inPdo) && name == QLatin1String("Name")) {
                const QString n = xs.readElementText().trimmed();
                if (inEntry) curEntry.name = n;
                else curEntry.pdoName = n;
                continue;
            }
            // 其余元素（Sm、Group、Opposite 等）整体跳过
            if (!inEntry && !inPdo && dev != nullptr)
                xs.skipCurrentElement();
            continue;
        }
        if (type == QXmlStreamReader::EndElement) {
            const QString name = xs.name().toString();
            if (name == QLatin1String("Entry") && inEntry) {
                inEntry = false;
                if (curEntry.bitLen <= 0) {
                    out.warnings << QStringLiteral(
                        "跳过位长无效的条目 %1/%2：%3")
                        .arg(curEntry.pdoIndex, 4, 16, QChar('0'))
                        .arg(curEntry.subIndex)
                        .arg(curEntry.name);
                } else {
                    const int dir = curEntry.input ? 1 : 0;
                    curEntry.bitOffset = dirOffset[dir];
                    dirOffset[dir] += curEntry.bitLen;
                    dev->entries.push_back(curEntry);
                }
            } else if (name == QLatin1String("RxPdo") || name == QLatin1String("TxPdo")) {
                inPdo = false;
            } else if (name == QLatin1String("Device")) {
                dev = nullptr;
            } else if (name == QLatin1String("Devices")) {
                inDevices = false;
            }
        }
    }

    if (xs.hasError()) {
        out.error = QStringLiteral("ESI 解析失败（行 %1）：%2")
                        .arg(xs.lineNumber())
                        .arg(xs.errorString());
        return out;
    }
    // 根元素校验：读到过 Device 才算 ESI
    if (out.devices.empty()) {
        out.error = QStringLiteral("未在文件中找到 ESI 设备描述"
                                   "（EtherCATInfo/Descriptions/Devices/Device）");
        return out;
    }
    return out;
}

//-----------------------------------------------------------------------------
// 对话框
//-----------------------------------------------------------------------------
EsiImportDialog::EsiImportDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("载入 ESI 文件"));
    setModal(true);
    setMinimumWidth(720);
    buildUi();
}

EsiImportDialog::EsiImportDialog(const QString& esiPath, QWidget* parent)
    : EsiImportDialog(parent)
{
    LoadFile(esiPath);
}

void EsiImportDialog::buildUi()
{
    auto* lay = new QVBoxLayout(this);
    // 无边框壳：统一由 MDialog 补装同款标题栏（仅关闭按钮）
    MDialog::ApplyChrome(this);

    auto* fileRow = new QHBoxLayout;
    auto* btn = new QPushButton(tr("载入 ESI 文件…"), this);
    m_fileLabel = new QLabel(tr("（未载入）"), this);
    m_fileLabel->setObjectName(QStringLiteral("hintLabel"));
    connect(btn, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("载入 ESI 文件"), QString(),
            tr("ESI 文件 (*.xml);;所有文件 (*)"));
        if (!path.isEmpty())
            LoadFile(path);
    });
    fileRow->addWidget(btn);
    fileRow->addWidget(m_fileLabel, 1);
    lay->addLayout(fileRow);

    auto* devRow = new QHBoxLayout;
    devRow->addWidget(new QLabel(tr("设备："), this));
    m_device = new QComboBox(this);
    m_device->setMinimumWidth(360);
    connect(m_device, &QComboBox::currentIndexChanged, this, [this] { repopulate(); });
    devRow->addWidget(m_device, 1);
    devRow->addWidget(new QLabel(tr("从站位置："), this));
    m_slave = new QSpinBox(this);
    m_slave->setRange(1, 65535);
    m_slave->setValue(1);
    devRow->addWidget(m_slave);
    lay->addLayout(devRow);

    m_table = new QTableWidget(0, 7, this);
    m_table->setHorizontalHeaderLabels({QString(), tr("方向"), tr("对象索引"),
                                        tr("名称"), tr("位长"), tr("位偏移"),
                                        tr("变量名")});
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Stretch);
    m_table->setColumnWidth(0, 34);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setEditTriggers(QAbstractItemView::DoubleClicked);
    m_table->verticalHeader()->setVisible(false);
    lay->addWidget(m_table, 1);

    lay->addWidget(new QLabel(
        tr("位偏移 = 运行时通道号，按 ESI 中 PDO 声明顺序对输出/输入各自线性累加；"
           "主站重映射 PDO 的设备请在表中手工修改。可双击编辑位偏移与变量名。"), this));
    lay->addWidget(new QLabel(
        tr("同一设备如需挂多个从站位置，请分多次导入。"), this));

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                         this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("确定"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        // 未载入文件/无解析结果时不能"确定"（原实现会追加一条空设备记录）
        if (m_parsed.devices.empty()) {
            QMessageBox::warning(this, tr("载入 ESI"),
                                 tr("尚未成功载入 ESI 文件，请先点击\"载入 ESI 文件…\"。"));
            return;
        }
        // 变量名合法性校验（与工程标识符规则一致）
        static const QRegularExpression ident(
            QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
        QStringList bad;
        QStringList badOffset;
        for (int r = 0; r < m_table->rowCount(); ++r) {
            if (m_table->item(r, 0) == nullptr ||
                m_table->item(r, 0)->checkState() != Qt::Checked)
                continue;
            const QString n = m_table->item(r, 6)
                                  ? m_table->item(r, 6)->text().trimmed()
                                  : QString();
            if (n.isEmpty() || !ident.match(n).hasMatch())
                bad << (n.isEmpty() ? tr("(空)") : n);
            // 位偏移 = 运行时通道号，必须是整数（原实现非法输入静默取 0）
            const QString off = m_table->item(r, 5)
                                    ? m_table->item(r, 5)->text().trimmed()
                                    : QString();
            bool ok = false;
            off.toInt(&ok);
            if (!ok)
                badOffset << tr("第 %1 行 '%2'").arg(r + 1).arg(off);
        }
        if (!bad.isEmpty()) {
            QMessageBox::warning(this, tr("载入 ESI"),
                                 tr("以下变量名不是合法标识符：\n%1")
                                     .arg(bad.join(QStringLiteral("、"))));
            return;
        }
        if (!badOffset.isEmpty()) {
            QMessageBox::warning(this, tr("载入 ESI"),
                                 tr("以下条目的位偏移不是整数：\n%1")
                                     .arg(badOffset.join(QStringLiteral("、"))));
            return;
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    lay->addWidget(buttons);
}

bool EsiImportDialog::LoadFile(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("载入 ESI"),
                             tr("无法打开文件：\n%1").arg(path));
        return false;
    }
    m_parsed = ParseEsiXml(QString::fromUtf8(f.readAll()));
    if (!m_parsed.error.isEmpty()) {
        QMessageBox::warning(this, tr("载入 ESI"), m_parsed.error);
        m_parsed = EsiParseResult{};
        return false;
    }
    m_filePath = path;
    m_fileLabel->setText(QDir::toNativeSeparators(path));
    m_device->blockSignals(true);
    m_device->clear();
    for (size_t i = 0; i < m_parsed.devices.size(); ++i) {
        const EsiDevice& d = m_parsed.devices[i];
        const QString label = QStringLiteral("%1 — %2（%3 个条目）")
                                  .arg(d.type.isEmpty() ? tr("(未命名)") : d.type,
                                       d.name.isEmpty() ? tr("(无名称)") : d.name)
                                  .arg(d.entries.size());
        m_device->addItem(label, int(i));
    }
    m_device->blockSignals(false);
    repopulate();
    return true;
}

void EsiImportDialog::repopulate()
{
    m_table->setRowCount(0);
    if (m_parsed.devices.empty())
        return;
    bool ok = false;
    const int idx = m_device->currentData().toInt(&ok);
    if (!ok || idx < 0 || idx >= int(m_parsed.devices.size()))
        return;
    const EsiDevice& dev = m_parsed.devices[size_t(idx)];

    QStringList used;  // 默认变量名去重
    for (const EsiEntry& e : dev.entries) {
        const int r = m_table->rowCount();
        m_table->insertRow(r);

        auto* chk = new QTableWidgetItem();
        chk->setCheckState(Qt::Checked);
        m_table->setItem(r, 0, chk);

        m_table->setItem(r, 1, [e] {
            auto* it = new QTableWidgetItem(e.input ? QObject::tr("输入")
                                                    : QObject::tr("输出"));
            it->setData(Qt::UserRole, e.input);  // 方向原始标志（不依赖译文）
            return it;
        }());
        m_table->setItem(r, 2, new QTableWidgetItem(QStringLiteral("0x%1/%2")
                                                       .arg(e.objIndex, 4, 16, QChar('0'))
                                                       .arg(e.subIndex, 2, 10, QChar('0'))));
        m_table->setItem(r, 3, new QTableWidgetItem(e.name));
        m_table->setItem(r, 4, new QTableWidgetItem(QString::number(e.bitLen)));
        m_table->setItem(r, 5, new QTableWidgetItem(QString::number(e.bitOffset)));

        QString base = autoName(e);
        QString candidate = base;
        for (int suffix = 2; used.contains(candidate, Qt::CaseInsensitive); ++suffix)
            candidate = QStringLiteral("%1_%2").arg(base).arg(suffix);
        used << candidate;
        m_table->setItem(r, 6, new QTableWidgetItem(candidate));
    }
}

QString EsiImportDialog::autoName(const EsiEntry& e)
{
    // 无名字的条目给"IN<位偏移>/OUT<位偏移>"（SanitizeIdent 对空输入返回 "Var"，
    // 那种命名对用户没有信息量）
    if (e.name.trimmed().isEmpty())
        return QStringLiteral("%1%2")
            .arg(e.input ? QStringLiteral("IN") : QStringLiteral("OUT"))
            .arg(e.bitOffset);
    return SanitizeIdent(e.name);
}

std::vector<ladderapp::IoBitConfig> EsiImportDialog::SelectedBits() const
{
    std::vector<ladderapp::IoBitConfig> out;
    const int slave = m_slave ? m_slave->value() : 1;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        const QTableWidgetItem* chk = m_table->item(r, 0);
        if (chk == nullptr || chk->checkState() != Qt::Checked)
            continue;
        ladderapp::IoBitConfig b;
        b.name = m_table->item(r, 6) ? m_table->item(r, 6)->text().trimmed().toStdString() : std::string();
        if (b.name.empty())
            continue;
        b.slave = slave;
        b.idx = m_table->item(r, 5) ? m_table->item(r, 5)->text().toInt() : 0;
        // 位长照抄 ESI 的 BitLen（第 4 列）：>1 的通道按多字节字段绑定，不再被折叠成
        // 单一位。运行期按 IEC 的地址档位把占位取整到 1/2/4 字节，所以 12/24 这类
        // 非标准宽度也能如实映射（原先一律降成 1 位，模拟量高位直接丢）。
        // 上限 32：直接地址没有 8 字节这一档，更宽的通道只映射低 32 位。
        const int bitLen = m_table->item(r, 4) ? m_table->item(r, 4)->text().toInt() : 1;
        b.bits = bitLen <= 1 ? 1 : (bitLen > 32 ? 32 : bitLen);
        b.input = m_table->item(r, 1)
                      ? m_table->item(r, 1)->data(Qt::UserRole).toBool()
                      : true;
        out.push_back(std::move(b));
    }
    return out;
}

ladderapp::EsiDeviceRef EsiImportDialog::DeviceRef() const
{
    ladderapp::EsiDeviceRef ref;
    ref.slave = m_slave ? m_slave->value() : 1;
    bool ok = false;
    const int idx = m_device ? m_device->currentData().toInt(&ok) : -1;
    if (ok && idx >= 0 && idx < int(m_parsed.devices.size())) {
        const EsiDevice& d = m_parsed.devices[size_t(idx)];
        ref.name = d.name.toStdString();
        ref.type = d.type.toStdString();
    }
    ref.file = m_filePath.toStdString();
    return ref;
}

bool EsiImportDialog::ImportAll(int deviceIndex, int slave,
                                std::vector<ladderapp::IoBitConfig>* out,
                                ladderapp::EsiDeviceRef* ref, QString* err)
{
    if (m_parsed.devices.empty()) {
        if (err) *err = tr("尚未成功载入 ESI 文件");
        return false;
    }
    if (deviceIndex < 0 || deviceIndex >= int(m_parsed.devices.size())) {
        if (err) *err = QStringLiteral("设备下标越界：%1").arg(deviceIndex);
        return false;
    }
    const EsiDevice& dev = m_parsed.devices[size_t(deviceIndex)];

    QStringList used;
    for (const EsiEntry& e : dev.entries) {
        ladderapp::IoBitConfig b;
        QString base = autoName(e);
        QString candidate = base;
        for (int suffix = 2; used.contains(candidate, Qt::CaseInsensitive); ++suffix)
            candidate = QStringLiteral("%1_%2").arg(base).arg(suffix);
        used << candidate;
        b.name = candidate.toStdString();
        b.slave = slave;
        b.idx = e.bitOffset;
        // 同 SelectedBits()：位宽照抄 ESI 的 BitLen，非标准宽度由运行期取整到
        // 1/2/4 字节档位；超过 32 位的只映射低 32 位。
        b.bits = e.bitLen <= 1 ? 1 : (e.bitLen > 32 ? 32 : e.bitLen);
        b.input = e.input;
        out->push_back(std::move(b));
    }
    if (ref != nullptr) {
        ref->slave = slave;
        ref->name = dev.name.toStdString();
        ref->type = dev.type.toStdString();
        ref->file = m_filePath.toStdString();
    }
    return true;
}
