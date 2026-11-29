#ifndef OPENAIRESPONSESPROVIDER_H
#define OPENAIRESPONSESPROVIDER_H
#include "AIProvider.h"

// OpenAI Responses API Provider
//
// 对应 OpenAI 新版 `/v1/responses` 端点（区别于 `/v1/chat/completions`）。
// 与 Chat Completions 的关键差异：
//   - 顶层字段 `input` 取代 `messages`，每条消息使用 `input_text`/`output_text` 内容块。
//   - 顶层 `instructions` 字段承载 system prompt（不再放入消息数组）。
//   - 工具 schema 扁平化：`{type:"function", name, description, parameters}`，不再嵌套 `function`。
//   - 工具调用以独立 item 表示：`type:"function_call"`，字段 `call_id`/`name`/`arguments` 直接顶层。
//   - 工具结果以 `type:"function_call_output"` item 提交，字段 `call_id`/`output`。
//   - 推理通过 `reasoning:{effort:"low|medium|high"}` 控制，思考内容输出在 `type:"reasoning"` item。
//   - SSE 事件强类型：response.output_text.delta / response.function_call_arguments.delta /
//     response.reasoning_summary_text.delta / response.completed 等。
class MVAICHAT_EXPORT OpenAIResponsesProvider : public AIProvider {
    Q_OBJECT
public:
    explicit OpenAIResponsesProvider(QObject *parent = nullptr) : AIProvider(parent) {}

    QString id() const override { return QStringLiteral("openai-responses"); }
    QString displayName() const override { return QStringLiteral("OpenAI (Responses API)"); }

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
    // Responses API 使用顶级 `instructions` 字段承载 system prompt
    bool systemAsTopLevelField() const override { return true; }
    // 工具结果以 function_call_output item 形式独立提交，不嵌入 user 消息
    bool toolResultsInUserMessage() const override { return false; }

    TokenUsage extractTokenUsage(const QJsonObject& usageObj) const override;
    void simpleComplete(const SimpleCompleteRequest& req) override;
};
#endif
