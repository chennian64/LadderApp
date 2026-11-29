#ifndef AGENTREGISTRY_H
#define AGENTREGISTRY_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QJsonArray>
#include <QJsonObject>
#include <QVector>
#include <functional>
#include "MVAIChat_global.h"
#include "AgentDef.h"

/// 集中管理 Agent 定义、工具定义、子 Agent 工具过滤、System Prompt 模板。
/// 所有 prompt 使用双机制加载（外部文件 > qrc 资源），与 AIChatDialog 保持一致。
class MVAICHAT_EXPORT AgentRegistry : public QObject
{
    Q_OBJECT
public:
    explicit AgentRegistry(QObject* parent = nullptr);

    // ── Prompt 加载（静态工具方法） ──
    static void loadPromptFromFile(const QString& name, const QString& prefix, QString& outPrompt);

    // ── Agent 管理 ──
    void initAgents();
    QString currentAgent() const { return _currentAgent; }
    void setCurrentAgent(const QString& name);
    const AgentDef* currentAgentDef() const;
    const AgentDef* findAgent(const QString& name) const;
    const QVector<AgentDef>& agents() const { return _agents; }
    QStringList availableAgentNames() const;
    QJsonArray agentListJson() const;
    bool hasAgent(const QString& name) const;
    void setAgentModelName(const QString& agentName, const QString& modelName);
    void setAgentThinkingMode(const QString& agentName, const QString& thinkingMode);
    void setAgentContextMax(const QString& agentName, const QString& contextMax);

    // ── System Prompt 模板 ──
    static QString loadSystemPrompt(const QString& name);
    QString systemToolInstructions(bool editorMode = false) const;
    QString systemSubagentInstructions(bool editorMode = false) const;
    QString systemOutputFormatting(bool editorMode = false) const;
    QString systemGptAgentInstructions(bool simpleMode = false) const;
    QString systemLangContext(const QString& lang) const;
    QString systemCompactionPrompt() const { return _sysCompactionPrompt; }
    QString systemWechatRule() const { return _sysWechatRule; }
    QString systemPonytailPrompt() const { return _sysPonytailPrompt; }
    QString systemSpecStep(int step) const;
    QString systemGoalPrompt() const { return _sysGoalPrompt; }
    /// Goal 第 0 步：向用户确认验收标准（澄清轮）的模板，含 %1=目标 %2=工程目录。
    QString systemGoalClarifyPrompt() const { return _sysGoalClarifyPrompt; }
    void loadAllSystemPrompts();

    // ── 工具定义 ──
    const QJsonArray& toolDefs() const { return _toolDefs; }
    void setToolDefs(const QJsonArray& defs) { _toolDefs = defs; }
    QJsonArray getToolsForCurrentAgent(bool hasNodeEditor) const;
    QJsonArray filterToolsForSubagent(const AgentDef& subDef, const AgentDef& primaryDef, bool hasNodeEditor) const;
    void appendTaskToolDef(QJsonArray& tools,
                           const QString& currentAgent) const;
    /// SendMessage（ZCode 对齐）：按 agentId 给已启动的子代理续聊（后台恢复）。
    void appendSendMessageToolDef(QJsonArray& tools) const;

    // ── Subagent 启动（委托到回调，避免依赖 dispatcher） ──
    using SubagentLaunchFn = std::function<void(const QString& agentName, const QString& prompt)>;
    void setSubagentLauncher(SubagentLaunchFn fn) { _subagentLauncher = std::move(fn); }
    void launchSubagentDirectly(const QString& agentName, const QString& prompt);

    // ── 提及解析 ──
    struct MentionResult {
        bool hasMention{false};
        QString agentName;
        QString prompt;
        bool isSkill{false};
    };
    MentionResult parseMention(const QString& message, const QSet<QString>& enabledSkills = {}) const;

Q_SIGNALS:
    void currentAgentChanged(const QString& name);
    void subagentLaunchRequested(const QString& agentName, const QString& prompt);

private:
    QVector<AgentDef> _agents;
    QString _currentAgent{QStringLiteral("build")};
    QJsonArray _toolDefs;

    // System prompt 模板（从文件加载）
    QString _sysToolInstructions;
    QString _sysToolInstructionsEditor;
    QString _sysSubagentInstructions;
    QString _sysSubagentInstructionsEditor;
    QString _sysOutputFormatting;
    QString _sysOutputFormattingEditor;
    QString _sysGptAgentInstructions;
    QString _sysGptAgentInstructionsSimple;
    QString _sysLangJavaScript;
    QString _sysLangCSharp;
    QString _sysLangExpression;
    QString _sysCompactionPrompt;
    QString _sysSpecStep1;
    QString _sysSpecStep2;
    QString _sysSpecStep3;
    QString _sysSpecStep4;
    QString _sysGoalPrompt;
    QString _sysGoalClarifyPrompt;
    QString _sysWechatRule;
    QString _sysPonytailPrompt;

    SubagentLaunchFn _subagentLauncher;
};

#endif // AGENTREGISTRY_H
