#ifndef TOOL_RESULT_COLLECTOR_H
#define TOOL_RESULT_COLLECTOR_H

#include <QMap>
#include <QJsonArray>
#include "ToolExecutionTypes.h"

class ToolResultCollector
{
public:
    void setExpectedCount(int count);
    void addResult(int index, const ToolCallResult& result);
    bool isComplete() const;
    bool wasEmitted() const { return _wasEmitted; }
    void markEmitted() { _wasEmitted = true; }
    QJsonArray collectOrderedResults() const;
    int receivedCount() const { return _receivedCount; }

private:
    QMap<int, ToolCallResult> _results;
    int _expectedCount{0};
    int _receivedCount{0};
    bool _wasEmitted{false};
};

#endif
