#ifndef ANTHROPICPROVIDER_H
#define ANTHROPICPROVIDER_H
#include "AIProvider.h"

class MVAICHAT_EXPORT AnthropicProvider : public AIProvider {
    Q_OBJECT
public:
    explicit AnthropicProvider(QObject *parent = nullptr) : AIProvider(parent) {}

    QString id() const override { return QStringLiteral("anthropic"); }
    QString displayName() const override { return QStringLiteral("Anthropic"); }

    QJsonArray formatTools(const QJsonArray& rawToolDefs) const override;
    QJsonObject formatToolChoice() const override;

    void setAuthHeaders(QNetworkRequest& req, const QString& apiKey) const override;

    ToolCallInfo extractToolCall(const QJsonObject& obj) const override;
    QJsonObject fixEmptyArgs(const QJsonObject& obj) const override;
    ToolResultInfo buildToolResult(const QString& id, const QString& content) const override;
    AssistantMessageInfo buildAssistantMessage(
        const QString& content, const QString& thinking,
        const QJsonArray& toolCalls) const override;

    QJsonObject buildRequestBody(
        const QString& model,
        const QJsonArray& messages,
        const QString& systemPrompt,
        const QJsonArray& tools,
        const QJsonObject& toolChoice,
        const QString& thinkingMode,
        int maxTokens,
        const QString& url) const override;

    QJsonArray normalizeMessages(const QJsonArray& messages, const QString& model = QString(), const QString& thinkingMode = QString()) const override;

    bool isStreamDone(const QString& line, const QJsonObject& parsedObj) const override;
    StreamLineResult parseStreamLine(
        const QByteArray& line,
        QJsonArray& pendingToolCalls,
        QMap<int, QJsonObject>& anthropicBlocks,
        ToolStream* toolStream = nullptr) const override;

    bool needsMaxTokens() const override { return true; }
    bool systemAsTopLevelField() const override { return true; }
    // 工具结果以独立 role:"tool" 消息存储（前端据此合并显示），
    // 发送时由 normalizeMessages 转为 user 消息 + tool_result 块
    bool toolResultsInUserMessage() const override { return false; }

    TokenUsage extractTokenUsage(const QJsonObject& usageObj) const override;
    void simpleComplete(const SimpleCompleteRequest& req) override;
};
#endif
