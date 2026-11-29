#ifndef TOKENUSAGETRACKER_H
#define TOKENUSAGETRACKER_H
#include <QObject>
#include <QMap>
#include <QMetaType>
#include <QVector>
#include <QVariantMap>
#include "MVAIChat_global.h"
#include "TokenOptConfig.h"

/** One row of the per-day usage ledger: usage produced by `model` requests that
 *  finished on `date`. Requests are folded per (date, model), so the serialized
 *  size grows with days x models rather than with the request count.
 *
 *  Role of the ledger: cumulative()/byModel() are the authoritative *totals*;
 *  the ledger is the authoritative *attribution* to a calendar day. Without it
 *  a conversation spanning midnight can only be booked entirely on one date
 *  (its last-message date), which moves yesterday's usage onto today.
 */
struct MVAICHAT_EXPORT UsageLedgerEntry {
    QString date;   // yyyy-MM-dd, local date the request finished on
    QString model;  // display name actually used by the request
    qint64 promptTokens{0};
    qint64 completionTokens{0};
    qint64 cacheHitTokens{0};
    qint64 cacheMissTokens{0};
    qint64 requestCount{0};
};
Q_DECLARE_METATYPE(UsageLedgerEntry)
Q_DECLARE_METATYPE(QVector<UsageLedgerEntry>)

/** Trim and collapse inner whitespace, so ' DeepSeek  41 ' and 'DeepSeek 41'
 *  become the same grouping key ('unknown' / display-name rows must not split
 *  because of stray spaces). Case is preserved — matching is case-insensitive
 *  only in the alias table, see AIChatHelper::canonicalModelName. */
QString MVAICHAT_EXPORT normalizeUsageModelKey(const QString& name);

class MVAICHAT_EXPORT TokenUsageTracker : public QObject {
    Q_OBJECT
public:
    explicit TokenUsageTracker(QObject *parent = nullptr);

    void setLastUsage(const TokenUsage& usage);
    void setCumulative(const CumulativeTokenUsage& cumulative);
    void setState(const TokenUsage& last, const CumulativeTokenUsage& cumulative);
    TokenUsage lastUsage() const;
    CumulativeTokenUsage cumulative() const;
    /// 按模型累计用量（key 与 chat config.modelName 同一命名空间）。
    /// 中途换模型后各模型的用量分别归集，统计页不再把总量算到最后一个模型上。
    const QMap<QString, CumulativeTokenUsage>& byModel() const { return m_byModel; }
    void setByModel(const QMap<QString, CumulativeTokenUsage>& byModel);
    /// Per-day usage ledger consumed by the statistics dashboard.
    /// NOTE: TokenUsageTracker is exported and compiled into several DLLs — it must
    /// NOT gain data members (layout change ⇒ every consumer has to be rebuilt).
    /// The ledger therefore lives in a dynamic QObject property, which keeps the
    /// object layout untouched and dies with the tracker automatically.
    QVector<UsageLedgerEntry> usageLedger() const;
    void setUsageLedger(const QVector<UsageLedgerEntry>& entries);
    void clearUsageLedger();

    /// "API model id -> display name" table, persisted alongside the usage data.
    /// Why it exists: model entries get deleted/renamed in the config, so resolving
    /// names purely against the *current* config at read time leaves retired models
    /// stranded as bare API ids — the same model then shows up as two rows.
    /// The table is captured at request time, so it ages with the usage data
    /// instead of with the config.
    /// NOTE: layout-neutral storage like the ledger — see usageLedger().
    QVariantMap modelNames() const;
    void setModelNames(const QVariantMap& names);
    /// Record that rawKey and displayName denote the same model (empty/equal ignored)
    void noteModelName(const QString& rawKey, const QString& displayName);
    /// Merge a whole table in: new values win, existing keys are kept, so deleting a
    /// model from the config does not erase a mapping learned earlier.
    void mergeModelNames(const QVariantMap& names);
    void clearModelNames() { setModelNames(QVariantMap()); }

    /// 默认归集模型：accumulate/accumulateExternal 未显式传模型时的归属目标
    void setActiveModel(const QString& model) { m_activeModel = model; }
    void accumulate(const QString& model = QString());
    void accumulateExternal(const TokenUsage& usage, const QString& model = QString());
    void reset();

Q_SIGNALS:
    void usageUpdated(const TokenUsage& last, const CumulativeTokenUsage& cumulative);

private:
    QString resolveModel(const QString& model) const;
    /// Fold `usage` into the (today, model) ledger row, creating it when absent.
    void recordLedgerEntry(const TokenUsage& usage, const QString& model);

    TokenUsage m_lastUsage;
    CumulativeTokenUsage m_cumulative;
    QMap<QString, CumulativeTokenUsage> m_byModel;
    QString m_activeModel;
};

#endif
