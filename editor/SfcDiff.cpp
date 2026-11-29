#include "SfcDiff.h"

#include "DiffJson.h"

#include <QHash>
#include <QSet>

namespace sfcdiff {

QJsonArray StepsOf(const QJsonObject &chart)
{
    const QJsonValue v = chart.value(QStringLiteral("steps"));
    return v.isArray() ? v.toArray() : QJsonArray();
}

QJsonArray TransitionsOf(const QJsonObject &chart)
{
    const QJsonValue v = chart.value(QStringLiteral("transitions"));
    return v.isArray() ? v.toArray() : QJsonArray();
}

namespace {

QJsonArray ActionsOf(const QJsonObject &chart)
{
    const QJsonValue v = chart.value(QStringLiteral("actions"));
    return v.isArray() ? v.toArray() : QJsonArray();
}

// 三张表按 kind 取用（回写要把归并序列拆回去，'S'/'T'/'A' 就是键序里用的字母）。
struct Tables {
    QJsonArray steps;
    QJsonArray trans;
    QJsonArray acts;

    const QJsonArray &of(char kind) const
    {
        switch(kind) {
        case 'T': return trans;
        case 'A': return acts;
        default:  return steps;
        }
    }
    QJsonArray &of(char kind)
    {
        switch(kind) {
        case 'T': return trans;
        case 'A': return acts;
        default:  return steps;
        }
    }
};

Tables TablesOf(const QJsonObject &chart)
{
    Tables t;
    t.steps = StepsOf(chart);
    t.trans = TransitionsOf(chart);
    t.acts = ActionsOf(chart);
    return t;
}

}  // namespace

std::vector<Entry> ChartEntries(const QJsonObject &chart,
                                bool ignoreComments, bool ignoreWhitespace)
{
    std::vector<Entry> out;
    const Tables t = TablesOf(chart);
    struct Bucket {
        char kind;
        QString name;
    };
    const Bucket buckets[] = {
        { 'S', QStringLiteral("步") },
        { 'T', QStringLiteral("转换") },
        { 'A', QStringLiteral("动作") },
    };
    for(const Bucket &b : buckets) {
        const QJsonArray &arr = t.of(b.kind);
        for(int i = 0; i < arr.size(); ++i) {
            Entry e;
            e.kind = b.kind;
            e.index = i;
            e.key = diffjson::KeyOf(arr.at(i), QString(QChar(b.kind)),
                                    ignoreComments, ignoreWhitespace);
            e.label = ElementLabel(arr.at(i), b.name, i);
            out.push_back(e);
        }
    }
    // 图级选项：flags 与 CalcActiveTransOnly（非默认时纳入差异键表，避免空白图引入噪声）
    const QJsonValue flagsVal = chart.value(QStringLiteral("flags"));
    if (flagsVal.isObject() && !flagsVal.toObject().isEmpty()) {
        Entry e;
        e.kind = 'F';
        e.index = 0;
        e.key = diffjson::KeyOf(flagsVal, QStringLiteral("F"),
                                ignoreComments, ignoreWhitespace);
        e.label = QStringLiteral("运行期标志配置（%1 项）").arg(flagsVal.toObject().size());
        out.push_back(e);
    }
    if (chart.value(QStringLiteral("CalcActiveTransOnly")).toBool(false)) {
        Entry e;
        e.kind = 'C';
        e.index = 0;
        e.key = diffjson::KeyOf(QJsonValue(true), QStringLiteral("C"),
                                ignoreComments, ignoreWhitespace);
        e.label = QStringLiteral("选项 · CalcActiveTransOnly = TRUE");
        out.push_back(e);
    }
    return out;
}

std::vector<std::string> ChartKeys(const QJsonObject &chart,
                                   bool ignoreComments, bool ignoreWhitespace)
{
    std::vector<std::string> keys;
    for(const Entry &e : ChartEntries(chart, ignoreComments, ignoreWhitespace))
        keys.push_back(e.key);
    return keys;
}

void ChartKeyLabels(const QJsonObject &chart, bool ignoreComments, bool ignoreWhitespace,
                    std::vector<std::string> *keys, QStringList *labels)
{
    if(keys == nullptr && labels == nullptr) return;
    for(const Entry &e : ChartEntries(chart, ignoreComments, ignoreWhitespace)) {
        if(keys != nullptr) keys->push_back(e.key);
        if(labels != nullptr) labels->append(e.label);
    }
}

QJsonObject MergeChart(const QJsonObject &left, const QJsonObject &right,
                       const std::vector<diffcore::VirtualSlot> &pick,
                       bool ignoreComments, bool ignoreWhitespace)
{
    const std::vector<Entry> le = ChartEntries(left, ignoreComments, ignoreWhitespace);
    const std::vector<Entry> re = ChartEntries(right, ignoreComments, ignoreWhitespace);
    const Tables lt = TablesOf(left);
    const Tables rt = TablesOf(right);

    // 记录每个归并元素的来源侧（0=左，1=右），以便冲突 ID 重编时同步重映射同侧转换端点。
    struct SourcedObj {
        int side = 0;
        QJsonObject obj;
    };
    std::vector<SourcedObj> rawSteps;
    std::vector<SourcedObj> rawTrans;
    QJsonArray mergedActs;
    QJsonValue mergedFlags;
    bool hasMergedFlags = false;
    bool mergedCalcActive = false;

    for (const diffcore::VirtualSlot &s : pick) {
        const std::vector<Entry> *es = nullptr;
        const Tables *ts = nullptr;
        const QJsonObject *srcChart = nullptr;
        int idx = -1;
        int side = 0;
        if (s.left >= 0 && s.left < (int)le.size()) {
            es = &le; ts = &lt; srcChart = &left; idx = s.left; side = 0;
        } else if (s.right >= 0 && s.right < (int)re.size()) {
            es = &re; ts = &rt; srcChart = &right; idx = s.right; side = 1;
        } else {
            continue;   // 该格不产出（采纳了对方的删除 / 被拒的新增）
        }
        const Entry &e = (*es)[(size_t)idx];
        if (e.kind == 'F') {
            mergedFlags = srcChart->value(QStringLiteral("flags"));
            hasMergedFlags = mergedFlags.isObject() && !mergedFlags.toObject().isEmpty();
            continue;
        }
        if (e.kind == 'C') {
            mergedCalcActive = srcChart->value(QStringLiteral("CalcActiveTransOnly")).toBool(false);
            continue;
        }
        const QJsonArray &src = ts->of(e.kind);
        if (e.index < 0 || e.index >= src.size()) continue;
        if (e.kind == 'S') rawSteps.push_back({side, src.at(e.index).toObject()});
        else if (e.kind == 'T') rawTrans.push_back({side, src.at(e.index).toObject()});
        else mergedActs.append(src.at(e.index));
    }

    auto maxSeqOf = [](const std::vector<SourcedObj> &items, QChar prefix) -> long long {
        long long m = 0;
        for (const auto &it : items) {
            const QString id = it.obj.value(QStringLiteral("id")).toString();
            if (id.startsWith(prefix)) {
                bool ok = false;
                const long long v = id.mid(1).toLongLong(&ok);
                if (ok && v > m) m = v;
            }
        }
        return m;
    };

    // 1) 校验/重编冲突步 ID，并保证初始步唯一性
    long long stepSeq = maxSeqOf(rawSteps, QLatin1Char('s'));
    QSet<QString> usedStepIds;
    QHash<QString, QString> stepRemap[2];
    int initialCount = 0;
    QJsonArray mergedSteps;
    for (auto &it : rawSteps) {
        QString id = it.obj.value(QStringLiteral("id")).toString();
        const QString origId = id;
        if (id.isEmpty() || usedStepIds.contains(id)) {
            do {
                id = QStringLiteral("s%1").arg(++stepSeq);
            } while (usedStepIds.contains(id));
            it.obj.insert(QStringLiteral("id"), id);
            if (!origId.isEmpty()) stepRemap[it.side].insert(origId, id);
        }
        usedStepIds.insert(id);
        if (it.obj.value(QStringLiteral("initial")).toBool(false)) {
            ++initialCount;
            if (initialCount > 1)
                it.obj.insert(QStringLiteral("initial"), false);
        }
        mergedSteps.append(it.obj);
    }
    if (initialCount == 0 && !mergedSteps.isEmpty()) {
        QJsonObject first = mergedSteps.at(0).toObject();
        first.insert(QStringLiteral("initial"), true);
        mergedSteps.replace(0, first);
    }

    // 2) 校验/重编冲突转换 ID、重映射端点并清理悬空转换
    long long transSeq = maxSeqOf(rawTrans, QLatin1Char('t'));
    QSet<QString> usedTransIds;
    QJsonArray mergedTrans;
    auto remapEndpoints = [&](const QJsonValue &val, int side) -> QJsonArray {
        QJsonArray outArr;
        auto pushMapped = [&](const QString &ep) {
            const QString mapped = stepRemap[side].value(ep, ep);
            if (!mapped.isEmpty() && usedStepIds.contains(mapped))
                outArr.append(mapped);
        };
        if (val.isString()) {
            pushMapped(val.toString());
        } else if (val.isArray()) {
            for (const QJsonValue &v : val.toArray())
                if (v.isString()) pushMapped(v.toString());
        }
        return outArr;
    };
    for (auto &it : rawTrans) {
        const QJsonValue fromVal = it.obj.value(QStringLiteral("from"));
        const QJsonValue toVal = it.obj.value(QStringLiteral("to"));
        const bool hadFrom = (fromVal.isString() && !fromVal.toString().isEmpty()) ||
                             (fromVal.isArray() && !fromVal.toArray().isEmpty());
        const bool hadTo = (toVal.isString() && !toVal.toString().isEmpty()) ||
                           (toVal.isArray() && !toVal.toArray().isEmpty());
        const QJsonArray fromArr = remapEndpoints(fromVal, it.side);
        const QJsonArray toArr = remapEndpoints(toVal, it.side);
        if ((hadFrom && fromArr.isEmpty()) || (hadTo && toArr.isEmpty())) continue;   // 清理悬空转换
        QString tid = it.obj.value(QStringLiteral("id")).toString();
        if (tid.isEmpty() || usedTransIds.contains(tid)) {
            do {
                tid = QStringLiteral("t%1").arg(++transSeq);
            } while (usedTransIds.contains(tid));
            it.obj.insert(QStringLiteral("id"), tid);
        }
        usedTransIds.insert(tid);
        it.obj.insert(QStringLiteral("from"), fromArr);
        it.obj.insert(QStringLiteral("to"), toArr);
        mergedTrans.append(it.obj);
    }

    QJsonObject out = left;
    out.insert(QStringLiteral("steps"), mergedSteps);
    out.insert(QStringLiteral("transitions"), mergedTrans);
    out.insert(QStringLiteral("actions"), mergedActs);
    if (hasMergedFlags) out.insert(QStringLiteral("flags"), mergedFlags);
    else out.remove(QStringLiteral("flags"));
    if (mergedCalcActive) out.insert(QStringLiteral("CalcActiveTransOnly"), true);
    else out.remove(QStringLiteral("CalcActiveTransOnly"));
    return out;
}

QString ElementLabel(const QJsonValue &element, const QString &kind, int index)
{
    const QJsonObject o = element.toObject();
    const QString id = o.value(QStringLiteral("id")).toString();
    const QString name = o.value(QStringLiteral("name")).toString();
    QString label = QStringLiteral("%1. %2").arg(index + 1).arg(kind);
    if(!id.isEmpty()) label += QLatin1Char(' ') + id;
    if(!name.isEmpty()) label += QStringLiteral(" · ") + name;
    return label;
}

int ElementCount(const QJsonObject &chart)
{
    int n = StepsOf(chart).size() + TransitionsOf(chart).size();
    const QJsonValue acts = chart.value(QStringLiteral("actions"));
    if(acts.isArray()) n += acts.toArray().size();
    return n;
}

QString ChartLabel(const QJsonObject &chart)
{
    const int acts = chart.value(QStringLiteral("actions")).toArray().size();
    return QStringLiteral("%1 步 · %2 转换 · %3 动作")
        .arg(StepsOf(chart).size())
        .arg(TransitionsOf(chart).size())
        .arg(acts);
}

}  // namespace sfcdiff
