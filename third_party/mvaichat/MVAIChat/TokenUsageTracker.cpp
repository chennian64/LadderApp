#include "TokenUsageTracker.h"
#include <QDate>
#include <QVariant>
#include <QDebug>
#include <QUuid>

namespace {
// Dynamic properties used as layout-neutral storage for the usage ledger and the
// model-name table (TokenUsageTracker must not gain data members — see header note).
const char kUsageLedgerProperty[] = "mvUsageLedger";
const char kModelNamesProperty[] = "mvModelNames";
}

QString normalizeUsageModelKey(const QString& name)
{
    QString out;
    out.reserve(name.size());
    bool pendingSpace = false;
    for (const QChar ch : name) {
        if (ch.isSpace()) {
            if (!out.isEmpty()) pendingSpace = true;
            continue;
        }
        if (pendingSpace) {
            out.append(QLatin1Char(' '));
            pendingSpace = false;
        }
        out.append(ch);
    }
    while (out.endsWith(QLatin1Char(' ')))
        out.chop(1);
    return out;
}

void TokenUsageTracker::clearUsageLedger()
{
    setProperty(kUsageLedgerProperty, QVariant());
}

QVector<UsageLedgerEntry> TokenUsageTracker::usageLedger() const
{
    const QVariant v = property(kUsageLedgerProperty);
    if (!v.isValid() || v.metaType() != QMetaType::fromType<QVector<UsageLedgerEntry>>())
        return {};
    return v.value<QVector<UsageLedgerEntry>>();
}

void TokenUsageTracker::setUsageLedger(const QVector<UsageLedgerEntry>& entries)
{
    setProperty(kUsageLedgerProperty, QVariant::fromValue(entries));
}

void TokenUsageTracker::recordLedgerEntry(const TokenUsage& usage, const QString& model)
{
    QVector<UsageLedgerEntry> ledger = usageLedger();
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    for (auto& e : ledger) {
        if (e.date != today || e.model != model) continue;
        e.promptTokens += usage.m_promptTokens;
        e.completionTokens += usage.m_completionTokens;
        e.cacheHitTokens += usage.m_cacheHitTokens;
        e.cacheMissTokens += usage.m_cacheMissTokens;
        e.requestCount += 1;
        setUsageLedger(ledger);
        return;
    }
    UsageLedgerEntry entry;
    entry.date = today;
    entry.model = model;
    entry.promptTokens = usage.m_promptTokens;
    entry.completionTokens = usage.m_completionTokens;
    entry.cacheHitTokens = usage.m_cacheHitTokens;
    entry.cacheMissTokens = usage.m_cacheMissTokens;
    entry.requestCount = 1;
    ledger.append(entry);
    setUsageLedger(ledger);
}

QVariantMap TokenUsageTracker::modelNames() const
{
    const QVariant v = property(kModelNamesProperty);
    if (!v.isValid()) return {};
    return v.toMap();
}

void TokenUsageTracker::setModelNames(const QVariantMap& names)
{
    setProperty(kModelNamesProperty, names.isEmpty() ? QVariant() : QVariant(names));
}

void TokenUsageTracker::noteModelName(const QString& rawKey, const QString& displayName)
{
    const QString key = normalizeUsageModelKey(rawKey).toLower();
    const QString value = normalizeUsageModelKey(displayName);
    if (key.isEmpty() || value.isEmpty() || key == value.toLower()) return;  // not a mapping
    QVariantMap names = modelNames();
    names.insert(key, value);
    setModelNames(names);
}

void TokenUsageTracker::mergeModelNames(const QVariantMap& names)
{
    if (names.isEmpty()) return;
    QVariantMap merged = modelNames();
    for (auto it = names.constBegin(); it != names.constEnd(); ++it) {
        const QString key = normalizeUsageModelKey(it.key()).toLower();
        const QString value = normalizeUsageModelKey(it.value().toString());
        if (key.isEmpty() || value.isEmpty()) continue;
        // Latest spelling of a renamed display name wins; the key itself survives,
        // so retiring a model from the config never loses the mapping.
        merged.insert(key, value);
    }
    setModelNames(merged);
}

TokenUsageTracker::TokenUsageTracker(QObject *parent)
    : QObject(parent)
{
    m_cumulative.m_sessionId = QUuid::createUuid().toString(QUuid::Id128);
}

void TokenUsageTracker::setLastUsage(const TokenUsage& usage)
{
    m_lastUsage = usage;
}

void TokenUsageTracker::setCumulative(const CumulativeTokenUsage& cumulative)
{
    m_cumulative = cumulative;
}

void TokenUsageTracker::setState(const TokenUsage& last, const CumulativeTokenUsage& cumulative)
{
    m_lastUsage = last;
    m_cumulative = cumulative;
    emit usageUpdated(m_lastUsage, m_cumulative);
}

TokenUsage TokenUsageTracker::lastUsage() const
{
    return m_lastUsage;
}

CumulativeTokenUsage TokenUsageTracker::cumulative() const
{
    return m_cumulative;
}

void TokenUsageTracker::setByModel(const QMap<QString, CumulativeTokenUsage>& byModel)
{
    m_byModel = byModel;
}

QString TokenUsageTracker::resolveModel(const QString& model) const
{
    QString m = normalizeUsageModelKey(model);
    if (m.isEmpty()) m = normalizeUsageModelKey(m_activeModel);
    if (m.isEmpty()) {
        // Nothing to attribute to — the row shows up as "unknown" on the dashboard.
        // Silent mis-grouping is much harder to notice than a log line.
        qWarning() << "[TokenUsageTracker] usage accumulated without a model"
                   << "(neither argument nor setActiveModel called) — booked under 'unknown'";
        return QStringLiteral("unknown");
    }
    // Fold a bare API id back onto the display name recorded at request time.
    // Doing it here (rather than at the call sites) covers every accumulator,
    // including subagent requests that hand over a raw id; without it each of them
    // opens its own row once the model disappears from the config.
    const QVariantMap names = modelNames();
    if (!names.isEmpty()) {
        const auto hit = names.constFind(m.toLower());
        if (hit != names.constEnd()) {
            const QString resolved = normalizeUsageModelKey(hit.value().toString());
            if (!resolved.isEmpty()) return resolved;
        }
    }
    return m;
}

void TokenUsageTracker::accumulate(const QString& model)
{
    const QString m = resolveModel(model);
    m_cumulative.accumulate(m_lastUsage);
    m_byModel[m].accumulate(m_lastUsage);
    recordLedgerEntry(m_lastUsage, m);
    emit usageUpdated(m_lastUsage, m_cumulative);
}

void TokenUsageTracker::accumulateExternal(const TokenUsage& usage, const QString& model)
{
    const QString m = resolveModel(model);
    m_cumulative.accumulate(usage);
    m_byModel[m].accumulate(usage);
    recordLedgerEntry(usage, m);
    emit usageUpdated(m_lastUsage, m_cumulative);
}

void TokenUsageTracker::reset()
{
    m_lastUsage = TokenUsage();
    m_cumulative.reset();
    m_cumulative.m_sessionId = QUuid::createUuid().toString(QUuid::Id128);
    m_byModel.clear();
    m_activeModel.clear();
    clearUsageLedger();
    clearModelNames();
    emit usageUpdated(m_lastUsage, m_cumulative);
}
