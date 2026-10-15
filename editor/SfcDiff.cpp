#include "SfcDiff.h"

#include "DiffJson.h"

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
    Tables merged;

    for(const diffcore::VirtualSlot &s : pick) {
        const std::vector<Entry> *es;
        const Tables *ts;
        int idx;
        if(s.left >= 0 && s.left < (int)le.size()) {
            es = &le; ts = &lt; idx = s.left;
        } else if(s.right >= 0 && s.right < (int)re.size()) {
            es = &re; ts = &rt; idx = s.right;
        } else {
            continue;   // 该格不产出（采纳了对方的删除 / 被拒的新增）
        }
        const Entry &e = (*es)[(size_t)idx];
        const QJsonArray &src = ts->of(e.kind);
        if(e.index < 0 || e.index >= src.size()) continue;
        merged.of(e.kind).append(src.at(e.index));
    }

    // 图表里除这三张表之外的键（将来的图级字段）保留自左：回写只归并元素。
    QJsonObject out = left;
    out.insert(QStringLiteral("steps"), merged.steps);
    out.insert(QStringLiteral("transitions"), merged.trans);
    out.insert(QStringLiteral("actions"), merged.acts);
    return out;
}

QString ElementLabel(const QJsonValue &element, const QString &kind, int index)
{
    const QJsonObject o = element.toObject();
    const QString id = o.value(QStringLiteral("id")).toString();
    const QString name = o.value(QStringLiteral("name")).toString();
    QString label = QStringLiteral("%1. %2 %3").arg(index + 1).arg(kind, id);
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
