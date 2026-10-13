#include "DeviceCatalog.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMimeData>
#include <QObject>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>

#include "EsiImportDialog.h"   // ParseEsiXml（静态纯函数，复用现成的 ESI 解析）

namespace {

const char* kVendorBeckhoff = "Beckhoff";
const char* kVendorInovance = QT_TRANSLATE_NOOP("QObject", "汇川（Inovance）");
const char* kVendorVirtual = QT_TRANSLATE_NOOP("QObject", "虚拟从站（ethercatsim）");
const char* kVendorOther = QT_TRANSLATE_NOOP("QObject", "通用");
const char* kVendorUser = QT_TRANSLATE_NOOP("QObject", "用户 ESI 库");

// 内置型号表。位/通道数只用于"一键生成 IO 位/加轴"的便利操作；真要按 PDO 精确
// 映射仍然走 ESI 导入对话框（那里解析真实 ESI）。
struct BuiltinRow {
    const char* type;
    const char* name;
    const char* vendor;
    const char* kind;
    int di, doBits, ai, ao;
    bool drive;
};

const BuiltinRow kBuiltin[] = {
    // ---- Beckhoff：耦合器 / 数字量 / 模拟量 ----
    {"EK1100", QT_TRANSLATE_NOOP("QObject", "EtherCAT 耦合器 EK1100（2 端口，分支起点）"), kVendorBeckhoff, "coupler", 0, 0, 0, 0, false},
    {"EK1110", QT_TRANSLATE_NOOP("QObject", "EtherCAT 扩展端子 EK1110"), kVendorBeckhoff, "coupler", 0, 0, 0, 0, false},
    {"EK1122", QT_TRANSLATE_NOOP("QObject", "EtherCAT 分支端子 EK1122（2 个网口）"), kVendorBeckhoff, "coupler", 0, 0, 0, 0, false},
    {"EL1002", QT_TRANSLATE_NOOP("QObject", "EL1002 2 通道数字量输入（24V DC）"), kVendorBeckhoff, "di", 2, 0, 0, 0, false},
    {"EL1004", QT_TRANSLATE_NOOP("QObject", "EL1004 4 通道数字量输入（24V DC）"), kVendorBeckhoff, "di", 4, 0, 0, 0, false},
    {"EL1008", QT_TRANSLATE_NOOP("QObject", "EL1008 8 通道数字量输入（24V DC）"), kVendorBeckhoff, "di", 8, 0, 0, 0, false},
    {"EL1012", QT_TRANSLATE_NOOP("QObject", "EL1012 2 通道数字量输入（24V DC，滤波 3ms）"), kVendorBeckhoff, "di", 2, 0, 0, 0, false},
    {"EL1014", QT_TRANSLATE_NOOP("QObject", "EL1014 4 通道数字量输入（24V DC，滤波 3ms）"), kVendorBeckhoff, "di", 4, 0, 0, 0, false},
    {"EL1018", QT_TRANSLATE_NOOP("QObject", "EL1018 8 通道数字量输入（24V DC，滤波 3ms）"), kVendorBeckhoff, "di", 8, 0, 0, 0, false},
    {"EL1252", QT_TRANSLATE_NOOP("QObject", "EL1252 2 通道数字量输入（带时间戳）"), kVendorBeckhoff, "di", 2, 0, 0, 0, false},
    {"EL2002", QT_TRANSLATE_NOOP("QObject", "EL2002 2 通道数字量输出（24V DC）"), kVendorBeckhoff, "do", 0, 2, 0, 0, false},
    {"EL2004", QT_TRANSLATE_NOOP("QObject", "EL2004 4 通道数字量输出（24V DC）"), kVendorBeckhoff, "do", 0, 4, 0, 0, false},
    {"EL2008", QT_TRANSLATE_NOOP("QObject", "EL2008 8 通道数字量输出（24V DC，0.5A）"), kVendorBeckhoff, "do", 0, 8, 0, 0, false},
    {"EL2016", QT_TRANSLATE_NOOP("QObject", "EL2016 16 通道数字量输出（24V DC）"), kVendorBeckhoff, "do", 0, 16, 0, 0, false},
    {"EL2622", QT_TRANSLATE_NOOP("QObject", "EL2622 2 通道继电器输出"), kVendorBeckhoff, "do", 0, 2, 0, 0, false},
    {"EL3102", QT_TRANSLATE_NOOP("QObject", "EL3102 2 通道模拟量输入（±10V，16 位）"), kVendorBeckhoff, "ai", 0, 0, 2, 0, false},
    {"EL3104", QT_TRANSLATE_NOOP("QObject", "EL3104 4 通道模拟量输入（±10V，16 位）"), kVendorBeckhoff, "ai", 0, 0, 4, 0, false},
    {"EL3162", QT_TRANSLATE_NOOP("QObject", "EL3162 2 通道模拟量输入（0…10V，16 位）"), kVendorBeckhoff, "ai", 0, 0, 2, 0, false},
    {"EL3202", QT_TRANSLATE_NOOP("QObject", "EL3202 2 通道 RTD 输入（PT100）"), kVendorBeckhoff, "ai", 0, 0, 2, 0, false},
    {"EL4002", QT_TRANSLATE_NOOP("QObject", "EL4002 2 通道模拟量输出（0…10V，12 位）"), kVendorBeckhoff, "ao", 0, 0, 0, 2, false},
    {"EL4004", QT_TRANSLATE_NOOP("QObject", "EL4004 4 通道模拟量输出（0…10V，12 位）"), kVendorBeckhoff, "ao", 0, 0, 0, 4, false},
    {"EL4132", QT_TRANSLATE_NOOP("QObject", "EL4132 2 通道模拟量输出（±10V，16 位）"), kVendorBeckhoff, "ao", 0, 0, 0, 2, false},
    // ---- 汇川（Inovance）：远程 IO 与伺服 ----
    {"GR10-EC", QT_TRANSLATE_NOOP("QObject", "GR10-EC EtherCAT 耦合器（远程 IO 起点）"), kVendorInovance, "coupler", 0, 0, 0, 0, false},
    {"GL10-1600ENDT", QT_TRANSLATE_NOOP("QObject", "GL10-1600ENDT 16 点数字量输入"), kVendorInovance, "di", 16, 0, 0, 0, false},
    {"GL10-3200ENDT", QT_TRANSLATE_NOOP("QObject", "GL10-3200ENDT 32 点数字量输出"), kVendorInovance, "do", 0, 32, 0, 0, false},
    {"IS620N", QT_TRANSLATE_NOOP("QObject", "IS620N 伺服驱动器（EtherCAT，CoE）"), kVendorInovance, "drive", 0, 0, 0, 0, true},
    {"SV635N", QT_TRANSLATE_NOOP("QObject", "SV635N 伺服驱动器（EtherCAT，CoE）"), kVendorInovance, "drive", 0, 0, 0, 0, true},
    {"SV660N", QT_TRANSLATE_NOOP("QObject", "SV660N 伺服驱动器（EtherCAT，CoE）"), kVendorInovance, "drive", 0, 0, 0, 0, true},
    {"SV680N", QT_TRANSLATE_NOOP("QObject", "SV680N 伺服驱动器（EtherCAT，CoE）"), kVendorInovance, "drive", 0, 0, 0, 0, true},
    {"SV820N", QT_TRANSLATE_NOOP("QObject", "SV820N 伺服驱动器（EtherCAT，CoE）"), kVendorInovance, "drive", 0, 0, 0, 0, true},
    // ---- 本机运行时真能对接的虚拟从站（ethercatsim）----
    {"VirtualIo", QT_TRANSLATE_NOOP("QObject", "虚拟 IO 从站（ethercatsim，16 入 / 16 出）"), kVendorVirtual, "io", 16, 16, 0, 0, false},
    {"VirtualDrive", QT_TRANSLATE_NOOP("QObject", "虚拟伺服轴（ethercatsim，可跑 MC_* 运动）"), kVendorVirtual, "drive", 0, 0, 0, 0, true},
    // ---- 兜底 ----
    {"GenericECAT", QT_TRANSLATE_NOOP("QObject", "通用 EtherCAT 从站（PDO 手填 / 后配 ESI）"), kVendorOther, "other", 0, 0, 0, 0, false},
};

// 从站记录 -> 目录条目（工程里已有的从站回填目录/拓扑用）
EcCatalogDevice FromSlave(const ladderapp::EsiDeviceRef& s)
{
    EcCatalogDevice d;
    d.type = QString::fromStdString(s.type);
    d.name = QString::fromStdString(s.name);
    d.vendor = QString::fromStdString(s.vendor);
    d.kind = QString::fromStdString(ladderapp::EcatKindOf(s));
    d.productCode = s.productCode;
    d.revision = QString::fromStdString(s.revisionNo);
    d.file = QString::fromStdString(s.file);
    d.drive = d.kind == QLatin1String("drive");
    return d;
}

}  // namespace

QString EcCatalogDevice::KindLabel() const
{
    // labels resolve via the "Lang" context (app_en.ts holds CJK-source->English entries; zh passes through)
    return QCoreApplication::translate("Lang",
                                       ladderapp::EcatKindLabel(kind.toStdString()));
}

QString EcCatalogDevice::Detail() const
{
    QStringList parts;
    // vendor/name are language-neutral data (used in MIME/caches); display looks them up in the QObject context;
    // msgids are extracted by the kBuiltin table's QT_TRANSLATE_NOOP ("QObject" context aligned on both sides)
    parts << (vendor.isEmpty() ? QObject::tr("未知厂商")
                               : QObject::tr(vendor.toUtf8().constData()))
          << KindLabel();
    if (diBits > 0) parts << QObject::tr("%1 点 DI").arg(diBits);
    if (doBits > 0) parts << QObject::tr("%1 点 DO").arg(doBits);
    if (aiCh > 0) parts << QObject::tr("%1 通道 AI").arg(aiCh);
    if (aoCh > 0) parts << QObject::tr("%1 通道 AO").arg(aoCh);
    if (!file.isEmpty()) parts << QFileInfo(file).fileName();
    return parts.join(QStringLiteral(" · "));
}

QJsonObject EcCatalogDevice::ToJson() const
{
    QJsonObject o;
    o[QStringLiteral("type")] = type;
    o[QStringLiteral("name")] = name;
    o[QStringLiteral("vendor")] = vendor;
    o[QStringLiteral("kind")] = kind;
    o[QStringLiteral("productCode")] = static_cast<double>(productCode);
    o[QStringLiteral("revision")] = revision;
    o[QStringLiteral("file")] = file;
    o[QStringLiteral("di")] = diBits;
    o[QStringLiteral("do")] = doBits;
    o[QStringLiteral("ai")] = aiCh;
    o[QStringLiteral("ao")] = aoCh;
    o[QStringLiteral("drive")] = drive;
    o[QStringLiteral("builtin")] = builtin;
    return o;
}

EcCatalogDevice EcCatalogDevice::FromJson(const QJsonObject& o)
{
    EcCatalogDevice d;
    d.type = o.value(QStringLiteral("type")).toString();
    d.name = o.value(QStringLiteral("name")).toString();
    d.vendor = o.value(QStringLiteral("vendor")).toString();
    d.kind = o.value(QStringLiteral("kind")).toString();
    d.productCode = static_cast<unsigned>(o.value(QStringLiteral("productCode")).toDouble());
    d.revision = o.value(QStringLiteral("revision")).toString();
    d.file = o.value(QStringLiteral("file")).toString();
    d.diBits = o.value(QStringLiteral("di")).toInt();
    d.doBits = o.value(QStringLiteral("do")).toInt();
    d.aiCh = o.value(QStringLiteral("ai")).toInt();
    d.aoCh = o.value(QStringLiteral("ao")).toInt();
    d.drive = o.value(QStringLiteral("drive")).toBool();
    d.builtin = o.value(QStringLiteral("builtin")).toBool();
    return d;
}

ladderapp::EsiDeviceRef EcCatalogDevice::ToSlave(int slave) const
{
    ladderapp::EsiDeviceRef s;
    s.slave = slave;
    s.name = name.toStdString();
    s.type = type.toStdString();
    s.vendor = vendor.toStdString();
    s.kind = kind.toStdString();
    s.productCode = productCode;
    s.revisionNo = revision.toStdString();
    s.file = file.toStdString();
    return s;
}

//-----------------------------------------------------------------------------
// DeviceCatalog
//-----------------------------------------------------------------------------
DeviceCatalog& DeviceCatalog::Instance()
{
    static DeviceCatalog inst;   // 进程内单例：目录是只读缓存 + 显式 Reload
    return inst;
}

QString DeviceCatalog::LibraryDir()
{
    const QString base =
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return (base.isEmpty() ? QDir::homePath() + QStringLiteral("/.ladderapp") : base) +
           QStringLiteral("/devicelib");
}

QString DeviceCatalog::MimeType()
{
    return QStringLiteral("application/x-ladderapp-ecat-device");
}

QMimeData* DeviceCatalog::MakeMime(const EcCatalogDevice& d)
{
    auto* m = new QMimeData;
    const QByteArray payload =
        QJsonDocument(d.ToJson()).toJson(QJsonDocument::Compact);
    m->setData(MimeType(), payload);
    m->setText(d.type);   // 拖到别处（文本框）也只是型号文本，不会变成乱码
    return m;
}

bool DeviceCatalog::FromMime(const QMimeData* m, EcCatalogDevice* out)
{
    if (m == nullptr || out == nullptr || !m->hasFormat(MimeType())) return false;
    const QJsonDocument doc = QJsonDocument::fromJson(m->data(MimeType()));
    if (!doc.isObject()) return false;
    *out = EcCatalogDevice::FromJson(doc.object());
    return !out->type.isEmpty();
}

void DeviceCatalog::ensureLoaded() const
{
    if (m_loaded) return;
    m_loaded = true;
    m_devices.clear();
    for (const BuiltinRow& r : kBuiltin) {
        EcCatalogDevice d;
        d.type = QString::fromLatin1(r.type);
        d.name = QString::fromUtf8(r.name);
        d.vendor = QString::fromUtf8(r.vendor);
        d.kind = QString::fromLatin1(r.kind);
        d.diBits = r.di;
        d.doBits = r.doBits;
        d.aiCh = r.ai;
        d.aoCh = r.ao;
        d.drive = r.drive;
        d.builtin = true;
        m_devices.push_back(d);
    }
    loadLibrary();
}

void DeviceCatalog::loadLibrary() const
{
    QDir dir(LibraryDir());
    if (!dir.exists()) return;

    // 缓存：catalog.json 里按"文件 + 大小 + 修改时间"记每个 ESI 的解析结果，
    // 库里文件多（每个几 MB 的大 ESI）时不必每次启动重解析。
    QHash<QString, QJsonObject> cache;
    QFile cacheFile(dir.filePath(QStringLiteral("catalog.json")));
    if (cacheFile.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(cacheFile.readAll());
        cacheFile.close();
        const QJsonArray arr = doc.object().value(QStringLiteral("files")).toArray();
        for (const QJsonValue& v : arr) {
            const QJsonObject o = v.toObject();
            cache.insert(o.value(QStringLiteral("path")).toString(), o);
        }
    }

    QJsonArray outFiles;
    QSet<QString> seenTypes;
    bool dirty = false;
    const QFileInfoList files =
        dir.entryInfoList({QStringLiteral("*.xml")}, QDir::Files, QDir::Name);
    for (const QFileInfo& fi : files) {
        const QString path = fi.absoluteFilePath();
        const QJsonObject hit = cache.value(path);
        QJsonArray devs;
        const bool fresh = hit.value(QStringLiteral("size")).toDouble() ==
                               static_cast<double>(fi.size()) &&
                           static_cast<qint64>(
                               hit.value(QStringLiteral("mtime")).toDouble()) ==
                               fi.lastModified().toSecsSinceEpoch();
        if (fresh) {
            devs = hit.value(QStringLiteral("devices")).toArray();
        } else {
            QFile f(path);
            if (!f.open(QIODevice::ReadOnly)) continue;
            const QString text = QString::fromUtf8(f.readAll());
            f.close();
            const EsiParseResult parsed = EsiImportDialog::ParseEsiXml(text);
            if (!parsed.error.isEmpty()) continue;
            for (const EsiDevice& dev : parsed.devices) {
                EcCatalogDevice d;
                d.type = dev.type;
                d.name = dev.name.isEmpty() ? dev.type : dev.name;
                d.vendor = QString::fromUtf8(kVendorUser);
                d.productCode = dev.productCode;
                d.file = path;
                int di = 0, doBits = 0, ai = 0, ao = 0;
                for (const EsiEntry& e : dev.entries) {
                    if (e.bitLen == 1) (e.input ? di : doBits) += 1;
                    else (e.input ? ai : ao) += 1;
                }
                d.diBits = di;
                d.doBits = doBits;
                d.aiCh = ai;
                d.aoCh = ao;
                d.kind = QString::fromLatin1(
                    ladderapp::InferEcatKind(d.type.toStdString(), d.name.toStdString()));
                d.drive = d.kind == QLatin1String("drive");
                if (!d.type.isEmpty()) devs.push_back(d.ToJson());
            }
            dirty = true;
        }
        outFiles.push_back(QJsonObject{{QStringLiteral("path"), path},
                                       {QStringLiteral("size"), static_cast<double>(fi.size())},
                                       {QStringLiteral("mtime"),
                                        static_cast<double>(fi.lastModified().toSecsSinceEpoch())},
                                       {QStringLiteral("devices"), devs}});
        for (const QJsonValue& v : devs) {
            EcCatalogDevice d = EcCatalogDevice::FromJson(v.toObject());
            if (d.type.isEmpty()) continue;
            const QString key = d.type.toLower();
            if (seenTypes.contains(key)) continue;   // 同型号只留一条（先导入的优先）
            seenTypes.insert(key);
            d.builtin = false;
            m_devices.push_back(d);
        }
    }

    if (dirty || outFiles.size() != cache.size()) {
        dir.mkpath(QStringLiteral("."));
        QFile w(cacheFile.fileName());
        if (w.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            w.write(QJsonDocument(QJsonObject{{QStringLiteral("files"), outFiles}})
                        .toJson(QJsonDocument::Compact));
        }
    }
}

const std::vector<EcCatalogDevice>& DeviceCatalog::Devices() const
{
    ensureLoaded();
    return m_devices;
}

QStringList DeviceCatalog::Vendors() const
{
    ensureLoaded();   // 同上
    QStringList out;
    for (const auto& d : m_devices)
        if (!out.contains(d.vendor)) out << d.vendor;
    return out;
}

std::vector<int> DeviceCatalog::ByVendor(const QString& vendor) const
{
    ensureLoaded();   // 查询入口也要触发懒加载：否则首次调用拿到空目录
    std::vector<int> out;
    for (size_t i = 0; i < m_devices.size(); ++i)
        if (m_devices[i].vendor == vendor) out.push_back(int(i));
    return out;
}

std::vector<int> DeviceCatalog::Search(const QString& text) const
{
    ensureLoaded();   // 同上：先保证内置表 + 用户库已就位
    std::vector<int> out;
    const QString t = text.trimmed();
    for (size_t i = 0; i < m_devices.size(); ++i) {
        const EcCatalogDevice& d = m_devices[i];
        if (t.isEmpty() || d.type.contains(t, Qt::CaseInsensitive) ||
            d.name.contains(t, Qt::CaseInsensitive) ||
            d.vendor.contains(t, Qt::CaseInsensitive) || d.KindLabel().contains(t)) {
            out.push_back(int(i));
        }
    }
    return out;
}

bool DeviceCatalog::ImportEsi(const QString& path, QString* err, int* added)
{
    ensureLoaded();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (err != nullptr) *err = QObject::tr("打不开文件：%1").arg(path);
        return false;
    }
    const QString text = QString::fromUtf8(f.readAll());
    f.close();
    const EsiParseResult parsed = EsiImportDialog::ParseEsiXml(text);
    if (!parsed.error.isEmpty()) {
        if (err != nullptr) *err = parsed.error;
        return false;
    }
    // 复制进设备库：下一台机器/下次启动都还在（ESI 是"外部节点"的唯一来源）
    const QString dir = LibraryDir();
    QDir().mkpath(dir);
    const QString dst = QDir(dir).filePath(QFileInfo(path).fileName());
    if (QFileInfo(path).absoluteFilePath() != QFileInfo(dst).absoluteFilePath()) {
        QFile::remove(dst);
        if (!QFile::copy(path, dst)) {
            if (err != nullptr)
                *err = QObject::tr("无法复制到设备库：%1").arg(QDir::toNativeSeparators(dst));
            return false;
        }
    }
    // 库里已存在的同型号条目按新文件覆盖（重导同一个 ESI 不该出现两份）
    m_devices.erase(std::remove_if(m_devices.begin(), m_devices.end(),
                                   [&](const EcCatalogDevice& d) {
                                       return !d.builtin &&
                                              QFileInfo(d.file).fileName() ==
                                                  QFileInfo(dst).fileName() &&
                                              !d.type.isEmpty();
                                   }),
                    m_devices.end());
    // 直接落库（不等下次 Reload）：导入完立刻能拖
    for (const EsiDevice& dev : parsed.devices) {
        EcCatalogDevice d;
        d.type = dev.type;
        d.name = dev.name.isEmpty() ? dev.type : dev.name;
        d.vendor = QString::fromUtf8(kVendorUser);
        d.productCode = dev.productCode;
        d.file = dst;
        int di = 0, doBits = 0, ai = 0, ao = 0;
        for (const EsiEntry& e : dev.entries) {
            if (e.bitLen == 1) (e.input ? di : doBits) += 1;
            else (e.input ? ai : ao) += 1;
        }
        d.diBits = di;
        d.doBits = doBits;
        d.aiCh = ai;
        d.aoCh = ao;
        d.kind = QString::fromLatin1(
            ladderapp::InferEcatKind(d.type.toStdString(), d.name.toStdString()));
        d.drive = d.kind == QLatin1String("drive");
        m_devices.push_back(d);
    }
    if (added != nullptr) *added = int(parsed.devices.size());

    // 缓存里对同路径旧条目作废（大小/时间对不上就会重解析，写回只是省一次判断）
    QFile cacheFile(QDir(dir).filePath(QStringLiteral("catalog.json")));
    QJsonArray files;
    if (cacheFile.open(QIODevice::ReadOnly)) {
        files = QJsonDocument::fromJson(cacheFile.readAll())
                    .object()
                    .value(QStringLiteral("files"))
                    .toArray();
        cacheFile.close();
    }
    QJsonArray kept;
    for (const QJsonValue& v : files)
        if (v.toObject().value(QStringLiteral("path")).toString() != dst) kept.push_back(v);
    if (cacheFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        cacheFile.write(QJsonDocument(QJsonObject{{QStringLiteral("files"), kept}})
                            .toJson(QJsonDocument::Compact));
    }
    return true;
}

bool DeviceCatalog::RemoveEsi(const QString& file, QString* err)
{
    ensureLoaded();
    if (file.isEmpty()) {
        if (err != nullptr) *err = QObject::tr("该条目是内置设备，不能删除");
        return false;
    }
    const QFileInfo fi(file);
    if (fi.absolutePath() != QFileInfo(LibraryDir()).absoluteFilePath()) {
        if (err != nullptr) *err = QObject::tr("只能删除设备库目录里的 ESI 文件");
        return false;
    }
    if (fi.exists() && !QFile::remove(fi.absoluteFilePath())) {
        if (err != nullptr) *err = QObject::tr("删除文件失败：%1").arg(fi.fileName());
        return false;
    }
    const QString name = fi.fileName();
    m_devices.erase(std::remove_if(m_devices.begin(), m_devices.end(),
                                   [&](const EcCatalogDevice& d) {
                                       return !d.builtin &&
                                              QFileInfo(d.file).fileName() == name;
                                   }),
                    m_devices.end());
    return true;
}

void DeviceCatalog::Reload()
{
    m_loaded = false;
    ensureLoaded();
}
