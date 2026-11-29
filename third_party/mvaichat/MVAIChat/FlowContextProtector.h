#ifndef FLOWCONTEXTPROTECTOR_H
#define FLOWCONTEXTPROTECTOR_H

#ifndef STANDALONE_AI

#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QString>
#include <QStringList>

class FlowContextProtector
{
public:
    enum class ProtectionPriority { Low = 0, Medium = 1, High = 2 };

    static void markFlowContextProtected(QJsonObject& toolResult, const QString& toolName);
};

#endif // STANDALONE_AI
#endif
