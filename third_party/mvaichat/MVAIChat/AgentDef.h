#ifndef AGENTDEF_H
#define AGENTDEF_H
#include <QString>
#include <QStringList>

struct AgentDef {
    QString name;
    QString description;
    QString mode;
    QString role;
    bool allowEditTools{true};
    bool allowBashTool{true};
    bool isAgentic{true};
    QString extraPrompt;
    QStringList parentAgents;
    QString modelName;
    QString thinkingMode;
    /// 「上下文 Max」：空 = 按设置中配置的限制；"default" = 固定 262144/48000
    QString contextMax;
};

#endif
