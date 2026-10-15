#ifndef DIFFJSON_H
#define DIFFJSON_H

#include <QJsonValue>
#include <QString>

#include <string>

// Shared JSON normalisation for the diff adapters (LD / SFC / FBD).
//
// Diagram elements carry layout coordinates that are not semantics, so the
// x/y keys are always dropped -- a step or block that only moved on the canvas
// must not show up as a change. Comment keys and whitespace runs are dropped
// on request, mirroring the two ignore switches of the compare UI.
namespace diffjson {

// Recursively rebuild the value with the switches applied. Objects keep the
// same keys (QJsonObject iterates in sorted key order, which is what makes the
// serialised form canonical).
QJsonValue Normalize(const QJsonValue &v, bool ignoreComments, bool ignoreWhitespace);

// One canonical key: prefix + ':' + the compact, key-sorted normalised JSON.
// The prefix keeps different element kinds (a step vs a transition) from ever
// comparing equal even when their payloads coincide.
std::string KeyOf(const QJsonValue &element, const QString &prefix,
                  bool ignoreComments, bool ignoreWhitespace);

}  // namespace diffjson

#endif // DIFFJSON_H
