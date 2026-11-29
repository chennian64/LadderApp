#include "HookManager.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <QUuid>

// ponytail: 命令经 cmd /c 执行（Windows-only，本产品目标平台），
// 因此支持任意 shell 语法（bat、带参数命令、管道）。移植非 Windows 需换 sh -c。
static constexpr int kHookTimeoutMs = 15000;
static constexpr int kMaxOutputLog = 400;   // 失败日志只截前 400 字符

QJsonObject HookManager::HookDef::toJson() const
{
    QJsonObject o;
    o[QStringLiteral("id")] = id;
    o[QStringLiteral("name")] = name;
    o[QStringLiteral("event")] = event;
    o[QStringLiteral("command")] = command;
    o[QStringLiteral("enabled")] = enabled;
    return o;
}

HookManager::HookDef HookManager::HookDef::fromJson(const QJsonObject& obj)
{
    HookDef h;
    h.id = obj[QStringLiteral("id")].toString();
    h.name = obj[QStringLiteral("name")].toString();
    h.event = obj[QStringLiteral("event")].toString();
    h.command = obj[QStringLiteral("command")].toString();
    h.enabled = obj[QStringLiteral("enabled")].toBool(true);
    return h;
}

HookManager::HookManager(QObject* parent)
    : QObject(parent)
{
    m_persistDir = resolvePersistPath();
    loadPersisted();
}

HookManager::~HookManager() = default;

QString HookManager::resolvePersistPath() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
        + QStringLiteral("/hooks");
}

QString HookManager::makeId()
{
    return QStringLiteral("hook_") + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
}

void HookManager::loadPersisted()
{
    m_hooks.clear();
    QFile f(m_persistDir + QStringLiteral("/hooks.json"));
    if (!f.open(QIODevice::ReadOnly)) return;
    const auto doc = QJsonDocument::fromJson(f.readAll());
    for (const auto& v : doc.array()) {
        HookDef h = HookDef::fromJson(v.toObject());
        if (!h.id.isEmpty() && !h.command.isEmpty() && !h.event.isEmpty())
            m_hooks.append(h);
    }
}

void HookManager::persist()
{
    QDir().mkpath(m_persistDir);
    QJsonArray arr;
    for (const auto& h : m_hooks) arr.append(h.toJson());
    QFile f(m_persistDir + QStringLiteral("/hooks.json"));
    if (f.open(QIODevice::WriteOnly))
        f.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
}

void HookManager::notify(const QString& event, const QJsonObject& data)
{
    for (const auto& hook : m_hooks) {
        if (!hook.enabled || hook.event != event) continue;
        QJsonObject payload;
        payload[QStringLiteral("hook_event_name")] = event;
        payload[QStringLiteral("timestamp")] = QDateTime::currentDateTime().toString(Qt::ISODate);
        payload[QStringLiteral("data")] = data;
        runHook(hook, payload);
    }
}

void HookManager::runHook(const HookDef& hook, const QJsonObject& payload)
{
    auto* proc = new QProcess(this);
    proc->setProcessChannelMode(QProcess::MergedChannels);
    // stdin 喂 JSON payload（Codex 同款约定），写完立即 EOF 让读取型脚本继续
    connect(proc, &QProcess::started, proc, [proc, payload]() {
        proc->write(QJsonDocument(payload).toJson(QJsonDocument::Compact));
        proc->closeWriteChannel();
    });
    const QString event = hook.event;
    const QString name = hook.name.isEmpty() ? hook.command : hook.name;
    connect(proc, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
        [proc, event, name](int code, QProcess::ExitStatus status) {
            if (code != 0 || status != QProcess::NormalExit) {
                const QString out = QString::fromLocal8Bit(proc->readAll().left(kMaxOutputLog));
                qWarning().noquote() << QStringLiteral("[Hook] '%1' (%2) failed: exit=%3\n%4")
                                            .arg(name, event).arg(code).arg(out);
            }
            proc->deleteLater();
        });
    // 超时强杀，防止失控脚本挂起进程池
    QTimer::singleShot(kHookTimeoutMs, proc, [proc]() {
        if (proc->state() != QProcess::NotRunning) {
            qWarning().noquote() << QStringLiteral("[Hook] timeout, killed");
            proc->kill();
        }
    });
    proc->start(QStringLiteral("cmd"), {QStringLiteral("/c"), hook.command});
}

QJsonArray HookManager::hooksJson() const
{
    QJsonArray arr;
    for (const auto& h : m_hooks) arr.append(h.toJson());
    return arr;
}

bool HookManager::addOrUpdateSimple(const QJsonObject& def)
{
    QString id = def[QStringLiteral("id")].toString();
    const QString event = def[QStringLiteral("event")].toString();
    const QString command = def[QStringLiteral("command")].toString().trimmed();
    if (event.isEmpty() || command.isEmpty()) return false;

    // 信任边界校验：命令必须可执行——仅拒绝空串；执行权归用户（与 Codex 一致）
    HookDef h;
    h.id = id.isEmpty() ? makeId() : id;
    h.name = def[QStringLiteral("name")].toString();
    h.event = event;
    h.command = command;
    h.enabled = def[QStringLiteral("enabled")].toBool(true);

    for (auto& existing : m_hooks) {
        if (existing.id == h.id) {
            existing = h;
            persist();
            Q_EMIT hookListChanged();
            return true;
        }
    }
    m_hooks.append(h);
    persist();
    Q_EMIT hookListChanged();
    return true;
}

bool HookManager::remove(const QString& id)
{
    for (int i = 0; i < m_hooks.size(); ++i) {
        if (m_hooks[i].id == id) {
            m_hooks.removeAt(i);
            persist();
            Q_EMIT hookListChanged();
            return true;
        }
    }
    return false;
}

bool HookManager::setEnabled(const QString& id, bool enabled)
{
    for (auto& h : m_hooks) {
        if (h.id == id) {
            h.enabled = enabled;
            persist();
            Q_EMIT hookListChanged();
            return true;
        }
    }
    return false;
}

bool HookManager::testHook(const QString& id)
{
    for (const auto& h : m_hooks) {
        if (h.id != id) continue;
        QJsonObject data;
        data[QStringLiteral("test")] = true;
        notify(h.event, data);
        return true;
    }
    return false;
}
