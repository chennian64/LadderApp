#ifndef PARTIALJSONPARSER_H
#define PARTIALJSONPARSER_H

#include <QJsonDocument>
#include <QString>
#include "MVAIChat_global.h"

class MVAICHAT_EXPORT PartialJsonParser {
public:
    static QJsonDocument parse(const QString& rawJson);
    static QJsonDocument parseWithRepair(const QString& rawJson, QString& outFixedRaw);
};

#endif
