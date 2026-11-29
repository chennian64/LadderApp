#ifndef AISTREAMPROCESSOR_H
#define AISTREAMPROCESSOR_H
#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMap>
#include <QSet>
#include <QElapsedTimer>
#include <QVector>
#include "MVAIChat_global.h"

enum class MVAICHAT_EXPORT StreamEventType {
    None = 0,
    RequestStart,
    StepStart,
    TextStart,
    TextDelta,
    TextEnd,
    ReasoningStart,
    ReasoningDelta,
    ReasoningEnd,
    ToolInputStart,
    ToolInputDelta,
    ToolInputEnd,
    ToolCall,
    ToolResult,
    ToolError,
    StepFinish,
    RequestFinish,
    ProviderError
};

struct MVAICHAT_EXPORT StreamEvent {
    StreamEventType type = StreamEventType::None;
    QString id;
    int index = 0;
    QString text;
    QString name;
    QJsonObject input;
    QString result;
    QString message;
    QString thinking;  // 与 text/tool_calls 同 chunk 的 reasoning 增量（事件类型互斥时的补偿通道）
    bool retryable = false;
    QString finishReason;
    QJsonObject usage;
    QJsonObject metadata;
    QJsonObject providerMetadata;
};

class AIProvider;
class ToolStream;

class MVAICHAT_EXPORT AIStreamProcessor : public QObject {
    Q_OBJECT
public:
    explicit AIStreamProcessor(AIProvider* provider,
                               QJsonArray* pendingToolCalls,
                               QMap<int,QJsonObject>* anthropicBlocks,
                               QObject *parent = nullptr);
    ~AIStreamProcessor();

    void setProvider(AIProvider* provider);
    void setAnthropicProvider(AIProvider* anthropicProvider);
    void setPendingToolCalls(QJsonArray* pendingToolCalls, QMap<int,QJsonObject>* anthropicBlocks);
    void setThinkingEnabled(bool enabled);
    void reset();

    StreamEvent processLine(const QByteArray& line);

    // 原始流录制（诊断用）：开启后逐行记下 SSE 原文与解析出的事件类型，
    // takeStreamLog() 由日志落盘方在流结束时取走。未开启时零开销。
    void setStreamLogEnabled(bool enabled) { m_streamLogEnabled = enabled; }
    QJsonArray takeStreamLog();

    static int estimateTokens(const QJsonValue& val);
    static int estimateMessagesTokens(const QJsonArray& messages);
    /// 同口径的快速估算：不构造 compact JSON 字符串，按 UTF-8 字节数逐值累加。
    /// 用在 GUI 热路径（子代理每轮 sendRequest）上，避免为估 token 把整段历史
    /// 序列化一遍；压缩阈值判断只需要近似值。
    static int estimateMessagesTokensFast(const QJsonArray& messages);
    /// Token cost of the image payloads referenced by `messages` only (excluded from the
    /// JSON-projection estimate because those records keep a file path, not the bytes).
    static int estimateImageTokens(const QJsonArray& messages);

private:
    // Merge new usage fields into m_lastUsage (non-zero values overwrite).
    // Anthropic streams usage across two events: message_start (input/cache)
    // and message_delta (output). Simple overwrite would lose earlier data.
    void mergeUsage(const QJsonObject& newUsage);
    AIProvider* m_provider{nullptr};
    AIProvider* m_anthropicProvider{nullptr};  // fallback for format auto-detection
    enum class SSEFormat { Unknown, OpenAI, Anthropic };
    SSEFormat m_detectedFormat = SSEFormat::Unknown;
    bool m_thinkingEnabled = true;
    QJsonArray* m_pendingToolCalls;
    QMap<int,QJsonObject>* m_anthropicBlocks;
    QJsonArray m_emptyToolCalls;           // fallback when pendingToolCalls is nullptr
    QMap<int,QJsonObject> m_emptyAnthropicBlocks; // fallback when anthropicBlocks is nullptr
    bool m_finishEmitted = false;
    QString m_lastFinishReason;
    QJsonObject m_lastUsage;
    ToolStream* m_toolStream;
    bool m_streamLogEnabled{false};
    QElapsedTimer m_logTimer;
    QVector<QJsonObject> m_streamLog;
};
#endif
