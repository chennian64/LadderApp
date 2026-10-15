#include "DiffJson.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace diffjson {

namespace {

// Collapse every run of whitespace into one space and trim. This is the
// reading of the ignore-whitespace switch: operands / bodies are free text
// here, so "X1  " and "X1" must compare equal.
QString CollapseWs(const QString &s)
{
    QString out;
    out.reserve(s.size());
    bool pending = false;
    for(const QChar &c : s) {
        if(c.isSpace()) {
            pending = !out.isEmpty();
            continue;
        }
        if(pending) {
            out.append(QLatin1Char(' '));
            pending = false;
        }
        out.append(c);
    }
    return out;
}

}  // namespace

QJsonValue Normalize(const QJsonValue &v, bool ignoreComments, bool ignoreWhitespace)
{
    if(v.isObject()) {
        QJsonObject out;
        const QJsonObject in = v.toObject();
        for(auto it = in.begin(); it != in.end(); ++it) {
            // Canvas coordinates are layout, not semantics.
            if(it.key() == QLatin1String("x") || it.key() == QLatin1String("y"))
                continue;
            // Element-level comment node (LD's "Comment", SFC/FBD's "Comment").
            // The rung-header key "RungComment" is LD-specific and handled by
            // the LD adapter before this point.
            if(ignoreComments && it.key() == QLatin1String("Comment"))
                continue;
            out.insert(it.key(), Normalize(it.value(), ignoreComments, ignoreWhitespace));
        }
        return out;
    }
    if(v.isArray()) {
        QJsonArray out;
        const QJsonArray in = v.toArray();
        for(const QJsonValue &e : in)
            out.append(Normalize(e, ignoreComments, ignoreWhitespace));
        return out;
    }
    if(ignoreWhitespace && v.isString())
        return QJsonValue(CollapseWs(v.toString()));
    return v;
}

std::string KeyOf(const QJsonValue &element, const QString &prefix,
                  bool ignoreComments, bool ignoreWhitespace)
{
    const QJsonValue n = Normalize(element, ignoreComments, ignoreWhitespace);
    QString s = prefix;
    s += QLatin1Char(':');
    s += QString::fromUtf8(
        QJsonDocument(n.toObject()).toJson(QJsonDocument::Compact));
    return s.toStdString();
}

}  // namespace diffjson
