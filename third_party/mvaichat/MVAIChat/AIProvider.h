#ifndef AIPROVIDER_H
#define AIPROVIDER_H
#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QJsonArray>
#include <QNetworkReply>
#include "MVAIChat_global.h"
#include "TokenOptConfig.h"

class ToolStream;

struct StreamLineResult {
    QString eventType;
    QString textDelta;
    QString thinkingDelta;
    QString finishReason;
    int blockIndex = -1;
    QString blockType;
    QString toolCallId;
    QString toolName;
    QString message;
    QJsonObject metadata;
};

struct ToolCallInfo {
    QString name;
    QString id;
    QString argsStr;
    QJsonObject originalObj;
};

struct ToolResultInfo {
    QJsonObject message;
    bool isUserWrapped;
    bool isError = false;
};

struct AssistantMessageInfo {
    QJsonObject message;
};

// 非流式单次补全请求（标题生成 / 轻量摘要等场景）。
// thinkingMode: "off" 表示不启用思考（多数实现=不传 reasoning/thinking 字段），
// 其余取值（low/medium/high/...）由各 provider 映射到自身格式。
struct SimpleCompleteRequest {
    QString url;
    QString apiKey;
    QString model;
    QString systemPrompt;
    QString userContent;
    /// 视觉转文本中继（Batch 9）：非空时 userContent 以「文字 + 图片」块数组发出，
    /// 取值是完整的 data URL（"data:image/png;base64,..."）。空 = 纯文本请求（既有行为）。
    QString imageDataUrl;
    int maxTokens = 512;
    QString thinkingMode = QStringLiteral("off");
    int timeoutMs = 30000;
    /// 模型条目的自定义请求头（设置页「请求头」；{session} 已由调用方替换）。
    /// 网关要求的头缺失时这类轻量请求会静默失败（标题/建议/记忆维护不出结果）。
    QJsonObject headers;
};

class MVAICHAT_EXPORT AIProvider : public QObject {
    Q_OBJECT
public:
    explicit AIProvider(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~AIProvider() = default;

    virtual QString id() const = 0;
    virtual QString displayName() const = 0;

    virtual QJsonArray formatTools(const QJsonArray& rawToolDefs) const = 0;
    virtual QJsonObject formatToolChoice() const = 0;

    virtual void setAuthHeaders(QNetworkRequest& req, const QString& apiKey) const = 0;

    virtual ToolCallInfo extractToolCall(const QJsonObject& obj) const = 0;
    virtual QJsonObject fixEmptyArgs(const QJsonObject& obj) const = 0;
    virtual ToolResultInfo buildToolResult(const QString& id, const QString& content) const = 0;
    virtual AssistantMessageInfo buildAssistantMessage(
        const QString& content, const QString& thinking,
        const QJsonArray& toolCalls) const = 0;

    virtual QJsonObject buildRequestBody(
        const QString& model,
        const QJsonArray& messages,
        const QString& systemPrompt,
        const QJsonArray& tools,
        const QJsonObject& toolChoice,
        const QString& thinkingMode,
        int maxTokens,
        const QString& url) const = 0;

    virtual QJsonArray normalizeMessages(const QJsonArray& messages, const QString& model = QString(), const QString& thinkingMode = QString()) const = 0;

    virtual bool isStreamDone(const QString& line, const QJsonObject& parsedObj) const = 0;
    virtual StreamLineResult parseStreamLine(
        const QByteArray& line,
        QJsonArray& pendingToolCalls,
        QMap<int, QJsonObject>& anthropicBlocks,
        ToolStream* toolStream = nullptr) const = 0;

    virtual bool needsMaxTokens() const = 0;
    virtual bool systemAsTopLevelField() const = 0;
    virtual bool toolResultsInUserMessage() const = 0;

    virtual TokenUsage extractTokenUsage(const QJsonObject& usageObj) const = 0;

    // 非流式单次补全（标题生成/轻量摘要用）。异步：结果统一经
    // simpleCompleteFinished(ok, text, errorMessage) 返回，text 为原始输出
    // （trim 后），清理/校验由调用方负责。
    // 同一 provider 同一时间只允许一个进行中的请求——调用方（标题调度器等）
    // 需自行保证串行；进行中再次调用时旧请求结果会被忽略。
    virtual void simpleComplete(const SimpleCompleteRequest& req) = 0;

Q_SIGNALS:
    void simpleCompleteFinished(bool ok, const QString& text, const QString& errorMessage);
};

#endif
