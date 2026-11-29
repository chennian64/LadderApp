#include "ToolResultCollector.h"

void ToolResultCollector::setExpectedCount(int count)
{
    _expectedCount = count;
    _receivedCount = 0;
    _wasEmitted = false;
    _results.clear();
}

void ToolResultCollector::addResult(int index, const ToolCallResult& result)
{
    if (_results.contains(index)) {
        return;
    }
    _results[index] = result;
    ++_receivedCount;
}

bool ToolResultCollector::isComplete() const
{
    return _receivedCount >= _expectedCount && _expectedCount > 0;
}

QJsonArray ToolResultCollector::collectOrderedResults() const
{
    QJsonArray arr;
    for (auto it = _results.constBegin(); it != _results.constEnd(); ++it) {
        QJsonObject obj;
        obj[QStringLiteral("tool_call_id")] = it.value().toolCallId;
        obj[QStringLiteral("result")] = it.value().result;
        obj[QStringLiteral("error")] = it.value().error;
        obj[QStringLiteral("images")] = it.value().images;
        obj[QStringLiteral("originalIndex")] = it.value().originalIndex;
        if (it.value().hasSubagentData()) {
            obj[QStringLiteral("subagentName")] = it.value().subagentName;
            obj[QStringLiteral("subagentDisplayHistory")] = it.value().subagentDisplayHistory;
            obj[QStringLiteral("subagentSessionKey")] = static_cast<qint64>(it.value().subagentSessionKey);
        }
        arr.append(obj);
    }
    return arr;
}
