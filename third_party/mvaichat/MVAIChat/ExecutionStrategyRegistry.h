#ifndef EXECUTION_STRATEGY_REGISTRY_H
#define EXECUTION_STRATEGY_REGISTRY_H

#include <QMap>
#include <QString>
#include "ToolExecutionTypes.h"

class ExecutionStrategyRegistry
{
public:
    void registerStrategy(const QString& toolName, ExecutionStrategy strategy);
    ExecutionStrategy lookup(const QString& toolName) const;
    static ExecutionStrategyRegistry* createDefault();

private:
    QMap<QString, ExecutionStrategy> _strategyMap;
};

#endif
