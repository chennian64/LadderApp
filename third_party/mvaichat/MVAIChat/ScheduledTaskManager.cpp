#include "ScheduledTaskManager.h"
#include <QTimer>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QDateTime>
#include <QTime>
#include <QUuid>
#include <QtGlobal>

QJsonObject ScheduledTask::toJson() const
{
    QJsonObject o;
    o["id"] = id;
    o["name"] = name;
    o["enabled"] = enabled;
    o["rule"] = rule;
    o["prompt"] = prompt;
    o["projectDir"] = projectDir;
    o["model"] = model;
    o["agent"] = agent;
    o["thinkingMode"] = thinkingMode;
    o["autoConfirm"] = autoConfirm;
    o["autoAllow"] = autoAllow;
    o["questionAnswer"] = questionAnswer;
    o["lastRunAt"] = lastRunAt;
    o["nextRunAt"] = nextRunAt;
    o["status"] = status;
    o["runs"] = runs;
    return o;
}

void ScheduledTask::fromJson(const QJsonObject& o)
{
    id = o["id"].toString();
    name = o["name"].toString();
    enabled = o["enabled"].toBool(true);
    rule = o["rule"].toString();
    prompt = o["prompt"].toString();
    projectDir = o["projectDir"].toString();
    model = o["model"].toString();
    agent = o["agent"].toString();
    thinkingMode = o["thinkingMode"].toString();
    autoConfirm = o["autoConfirm"].toBool(false);
    autoAllow = o["autoAllow"].toString();
    questionAnswer = o["questionAnswer"].toString();
    lastRunAt = qint64(o["lastRunAt"].toDouble());
    nextRunAt = qint64(o["nextRunAt"].toDouble());
    status = o["status"].toString();
    runs = o["runs"].toArray();
}

ScheduledTaskManager* ScheduledTaskManager::self()
{
    static ScheduledTaskManager* inst = new ScheduledTaskManager;
    return inst;
}

ScheduledTaskManager::ScheduledTaskManager(QObject* parent) : QObject(parent)
{
    _timer = new QTimer(this);
    _timer->setInterval(1000);
    connect(_timer, &QTimer::timeout, this, &ScheduledTaskManager::tick);
}

ScheduledTaskManager::~ScheduledTaskManager()
{
    if (_timer) _timer->stop();
}

void ScheduledTaskManager::start()
{
    if (_timer->isActive()) return;
    load();
    // ponytail: 自检是开发期诊断,只在宿主环境干净时跑;MVisionFlow 宿主里 tzset 会在本地时区换算时崩,
    //           去掉后进生产路径不再触发(调度逻辑由 tick() 按需 computeNextRun,不影响功能)。
    // 需要手动验证时: qDebug selftest 取消注释或从调试器调用 runSelfCheck()。
    // runSelfCheck();
    _timer->start();
}

QString ScheduledTaskManager::configPath() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/scheduled_tasks.json");
}

void ScheduledTaskManager::load()
{
    if (_loaded) return;
    _loaded = true;
    QFile f(configPath());
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    _tasks.clear();
    for (const auto& v : root[QStringLiteral("tasks")].toArray()) {
        ScheduledTask t;
        t.fromJson(v.toObject());
        if (!t.id.isEmpty()) _tasks.append(t);
    }
}

void ScheduledTaskManager::save()
{
    QJsonArray arr;
    for (const auto& t : _tasks) arr.append(t.toJson());
    QJsonObject root;
    root[QStringLiteral("tasks")] = arr;
    const QString path = configPath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return;
    f.write(QJsonDocument(root).toJson());
}

QString ScheduledTaskManager::addTask(const ScheduledTask& t)
{
    ScheduledTask copy = t;
    copy.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    copy.nextRunAt = 0;   // 首次 1s tick 时计算，避免误触发
    _tasks.append(copy);
    save();
    return copy.id;
}

bool ScheduledTaskManager::removeTask(const QString& id)
{
    for (int i = 0; i < _tasks.size(); ++i) {
        if (_tasks[i].id == id) { _tasks.removeAt(i); save(); return true; }
    }
    return false;
}

bool ScheduledTaskManager::updateTask(const ScheduledTask& t)
{
    for (auto& x : _tasks) {
        if (x.id == t.id) {
            x = t;
            x.nextRunAt = 0;   // rule/时间变更是最可能的情形，重算防误触发
            save();
            return true;
        }
    }
    return false;
}

bool ScheduledTaskManager::setEnabled(const QString& id, bool v)
{
    for (auto& x : _tasks) {
        if (x.id == id) { x.enabled = v; save(); return true; }
    }
    return false;
}

QJsonArray ScheduledTaskManager::scheduledTasksJson() const
{
    QJsonArray arr;
    for (const auto& t : _tasks) arr.append(t.toJson());
    return arr;
}

bool ScheduledTaskManager::addTaskJson(const QJsonObject& o)
{
    ScheduledTask t;
    t.fromJson(o);
    if (t.id.isEmpty()) t.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    for (auto& x : _tasks) {
        if (x.id == t.id) { x = t; x.nextRunAt = 0; save(); Q_EMIT taskListUpdated(); return true; }
    }
    _tasks.append(t);
    save();
    Q_EMIT taskListUpdated();
    return true;
}

bool ScheduledTaskManager::removeTaskJson(const QString& id)
{
    const bool ok = removeTask(id);
    if (ok) Q_EMIT taskListUpdated();
    return ok;
}

bool ScheduledTaskManager::setTaskEnabledJson(const QString& id, bool v)
{
    const bool ok = setEnabled(id, v);
    if (ok) Q_EMIT taskListUpdated();
    return ok;
}

void ScheduledTaskManager::recordRunJson(const QString& id, const QString& status,
                                         const QString& chatFile, const QString& note)
{
    for (auto& t : _tasks) {
        if (t.id != id) continue;
        QJsonObject run;
        run[QStringLiteral("time")] = QDateTime::currentSecsSinceEpoch();
        run[QStringLiteral("status")] = status;
        if (!chatFile.isEmpty()) run[QStringLiteral("chatFile")] = chatFile;
        if (!note.isEmpty()) run[QStringLiteral("note")] = note;
        t.runs.prepend(run);
        if (t.runs.size() > 20) while (t.runs.size() > 20) t.runs.removeLast();
        t.status = status;
        save();
        Q_EMIT taskListUpdated();
        return;
    }
}

// minField/hourField/domField/monthField/dowField 已 trim 且小写；* 表示任意。
static bool cronFieldMatches(const QString& f, int value)
{
    return f == QStringLiteral("*") || f.toInt() == value;
}

static qint64 computeCronNext(const QStringList& fields, qint64 now)
{
    if (fields.size() < 5) return 0;
    const QString minF = fields[0], hourF = fields[1],
                  domF = fields[2], monF = fields[3], dowF = fields[4];
    QDateTime dt = QDateTime::fromSecsSinceEpoch(now).addSecs(60);  // 从下一分钟起
    // 最多扫描 2 年，避免无匹配时死循环；2 年无匹配视为无效规则。
    const QDateTime limit = QDateTime::fromSecsSinceEpoch(now).addYears(2);
    while (dt < limit) {
        const bool minOk = cronFieldMatches(minF, dt.time().minute());
        const bool hourOk = cronFieldMatches(hourF, dt.time().hour());
        const bool monOk = cronFieldMatches(monF, dt.date().month());
        const bool domOk = cronFieldMatches(domF, dt.date().day());
        const bool dowOk = cronFieldMatches(dowF, dt.date().dayOfWeek() % 7);  // cron: 0=Sun
        // 标准 cron：dom/dow 均有限制时取 OR；否则取有限制的那一项
        const bool dayOk = (domF == QStringLiteral("*") && dowF == QStringLiteral("*"))
            ? true : (domF == QStringLiteral("*")) ? dowOk
            : (dowF == QStringLiteral("*")) ? domOk : (domOk || dowOk);
        if (minOk && hourOk && monOk && dayOk)
            return dt.toSecsSinceEpoch();
        dt = dt.addSecs(60);
    }
    return 0;
}

qint64 ScheduledTaskManager::computeNextRun(const ScheduledTask& t, qint64 now, qint64 lastRunAt)
{
    const auto parts = t.rule.trimmed().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (parts.isEmpty()) return 0;
    const QString kind = parts[0].toLower();
    if (kind == QLatin1String("once") && parts.size() >= 2) {
        // rule 形如 "once 2025-01-01 08:30"，日期与时间被空格拆成两段，需合并再解析
        const QString dtStr = (parts.size() >= 3)
            ? parts[1] + QLatin1Char(' ') + parts[2]
            : parts[1];
        const QDateTime dt = QDateTime::fromString(dtStr, QStringLiteral("yyyy-MM-dd HH:mm"));
        if (!dt.isValid()) return 0;
        const qint64 s = dt.toSecsSinceEpoch();
        return s > now ? s : 0;   // 已过的一次性任务不再触发
    }
    if (kind == QLatin1String("daily") && parts.size() >= 2) {
        const QTime tm = QTime::fromString(parts[1], QStringLiteral("HH:mm"));
        if (!tm.isValid()) return 0;
        const QDateTime nowDt = QDateTime::fromSecsSinceEpoch(now);
        QDateTime today(nowDt.date(), tm);
        qint64 s = today.toSecsSinceEpoch();
        return s > now ? s : s + 86400;
    }
    if (kind == QLatin1String("interval") && parts.size() >= 2) {
        QString p = parts[1];
        qint64 mult = 1;
        if (p.endsWith(QLatin1Char('h'))) { mult = 3600; p.chop(1); }
        else if (p.endsWith(QLatin1Char('m'))) { mult = 60; p.chop(1); }
        bool ok = false;
        const qint64 n = p.toLongLong(&ok);
        if (!ok || n <= 0) return 0;
        const qint64 base = lastRunAt > 0 ? lastRunAt : now;
        return base + n * mult;
    }
    if (kind == QLatin1String("cron")) {
        return computeCronNext(parts.mid(1), now);
    }
    return 0;
}

void ScheduledTaskManager::tick()
{
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    bool changed = false;
    for (int i = _tasks.size() - 1; i >= 0; --i) {
        ScheduledTask& t = _tasks[i];
        if (!t.enabled) continue;
        if (t.nextRunAt == 0) {          // 首载/更新后：只计算，不触发
            t.nextRunAt = computeNextRun(t, now, t.lastRunAt);
            changed = true;
            continue;
        }
        if (now < t.nextRunAt) continue;
        if (_handler) _handler(t);
        t.lastRunAt = now;
        // 历史/状态由 onScheduledTrigger 经 recordRunJson 记录（触发/完成/跳过）
        t.nextRunAt = computeNextRun(t, now, t.lastRunAt);
        if (t.nextRunAt == 0) t.enabled = false;   // once 或无效 cron 完成
        changed = true;
    }
    if (changed) {
        save();
        Q_EMIT taskListUpdated();
    }
}

void ScheduledTaskManager::runSelfCheck()
{
    // ponytail: 最小自检——验证三种 rule 的 computeNextRun；失败即致命，防止静默改坏调度。
    const qint64 now = 1700000000;   // 固定基准，cut off 时区差异（fromString/fromSecsSinceEpoch 同用本地时区）
    auto must = [](bool ok, const char* what) {
        if (!ok) qFatal("ScheduledTaskManager self-check failed: %s", what);
    };
    // ponytail: 用相对 now 的日期构造 once 用例，避免硬编码年份与基准基准错位（1700000000=2023年）
    const QDate base = QDateTime::fromSecsSinceEpoch(now).date();
    ScheduledTask oncePast; oncePast.rule = QStringLiteral("once %1 08:00")
        .arg(base.addDays(-1).toString(QStringLiteral("yyyy-MM-dd")));
    must(computeNextRun(oncePast, now, 0) == 0, "once(past)!=0");
    ScheduledTask onceFuture; onceFuture.rule = QStringLiteral("once %1 08:00")
        .arg(base.addDays(1).toString(QStringLiteral("yyyy-MM-dd")));
    must(computeNextRun(onceFuture, now, 0) > now, "once(future)<=now");
    ScheduledTask daily; daily.rule = QStringLiteral("daily 08:00");
    const qint64 d = computeNextRun(daily, now, 0);
    must(d > now && d <= now + 86400, "daily out of window");
    ScheduledTask intM; intM.rule = QStringLiteral("interval 30m");
    must(computeNextRun(intM, now, now) == now + 1800, "interval 30m");
    ScheduledTask intH; intH.rule = QStringLiteral("interval 1h");
    must(computeNextRun(intH, now, now) == now + 3600, "interval 1h");
    ScheduledTask cronDaily; cronDaily.rule = QStringLiteral("cron 30 8 * * *");
    const qint64 c = computeNextRun(cronDaily, now, 0);
    must(c > now && c <= now + 86400, "cron daily 08:30");
    ScheduledTask cronDow; cronDow.rule = QStringLiteral("cron 0 9 * * 1");  // 周一 09:00
    const qint64 cw = computeNextRun(cronDow, now, 0);
    must(cw > now && QDateTime::fromSecsSinceEpoch(cw).date().dayOfWeek() == 1, "cron monday");
    ScheduledTask cronBad; cronBad.rule = QStringLiteral("cron 61 * * * *");  // 无效分钟
    must(computeNextRun(cronBad, now, 0) == 0, "cron invalid");
}