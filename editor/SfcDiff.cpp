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

std::vector<std::string> ChartKeys(const QJsonObject &chart,
                                   bool ignoreComments, bool ignoreWhitespace)
{
    std::vector<std::string> keys;
    ChartKeyLabels(chart, ignoreComments, ignoreWhitespace, &keys, nullptr);
    return keys;
}

void ChartKeyLabels(const QJsonObject &chart, bool ignoreComments, bool ignoreWhitespace,
                    std::vector<std::string> *keys, QStringList *labels)
{
    const QJsonArray steps = StepsOf(chart);
    for(int i = 0; i < steps.size(); ++i) {
        if(keys != nullptr)
            keys->push_back(diffjson::KeyOf(steps.at(i), QStringLiteral("S"),
                                            ignoreComments, ignoreWhitespace));
        if(labels != nullptr)
            labels->append(ElementLabel(steps.at(i), QStringLiteral("步"), i));
    }
    const QJsonArray trans = TransitionsOf(chart);
    for(int i = 0; i < trans.size(); ++i) {
        if(keys != nullptr)
            keys->push_back(diffjson::KeyOf(trans.at(i), QStringLiteral("T"),
                                            ignoreComments, ignoreWhitespace));
        if(labels != nullptr)
            labels->append(ElementLabel(trans.at(i), QStringLiteral("转换"), i));
    }
    const QJsonValue acts = chart.value(QStringLiteral("actions"));
    if(acts.isArray()) {
        const QJsonArray a = acts.toArray();
        for(int i = 0; i < a.size(); ++i) {
            if(keys != nullptr)
                keys->push_back(diffjson::KeyOf(a.at(i), QStringLiteral("A"),
                                                ignoreComments, ignoreWhitespace));
            if(labels != nullptr)
                labels->append(ElementLabel(a.at(i), QStringLiteral("动作"), i));
        }
    }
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
