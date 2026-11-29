#ifndef AICHATSUGGESTIONGENERATOR_H
#define AICHATSUGGESTIONGENERATOR_H

#include <QObject>
#include <QString>
#include <QStringList>
#include "AIProvider.h"
#include "MVAIChat_global.h"

/// 下一步对话推荐生成器：一轮回答完成后，调用当前配置的大模型生成若干条
/// "用户接下来最可能发送的消息"候选（与 AIChatTitleGenerator 同模式）。
///
/// 1. 非流式请求走 AIProvider::simpleComplete（复用各 provider 的协议处理与
///    兜底解析），不接入 _streamController，不污染聊天历史，结果只经
///    finished/failed 信号回传。
/// 2. 同一时间只允许一个请求；进行中再次调用会先 cancel 旧请求（最新优先）。
/// 3. 超时由 provider 内部 transferTimeout（默认 30s）保证；失败由调用方静默忽略。
class MVAICHAT_EXPORT AIChatSuggestionGenerator : public QObject
{
    Q_OBJECT
public:
    explicit AIChatSuggestionGenerator(QObject* parent = nullptr);
    ~AIChatSuggestionGenerator() override;

    /// 设置负责网络请求的 provider（按发起会话的 apiType 选择传入）
    void setProvider(AIProvider* provider);

    /// 记录 endpoint（调用方从发起会话的 per-session 快照读取）。
    /// headers 为模型条目的自定义请求头（{session} 已由调用方替换）
    void setEndpoint(const QString& apiUrl, const QString& apiKey,
                     const QString& model, const QString& apiType,
                     const QJsonObject& headers = QJsonObject());

    /// 辅助请求思考模式（默认 off；reasoning-only 模型由调用方传最低合法档）
    void setThinkingMode(const QString& m) { m_thinkingMode = m; }

    bool isBusy() const;

    /// 取消当前请求（若有）：结果将被丢弃，不再发送 finished/failed
    void cancel();

    /// 发起一次推荐生成请求。digest 为最近一轮对话摘要文本；requestId 由调用方
    /// 提供（通常为会话 id），在结果信号中原样回传。
    void generateSuggestions(const QString& requestId, const QString& digest);

Q_SIGNALS:
    void finished(const QString& requestId, const QStringList& suggestions);
    void failed(const QString& requestId, const QString& errorMessage);

private:
    void onSimpleCompleteFinished(bool ok, const QString& text, const QString& errorMessage);
    QStringList parseSuggestions(QString text) const;

    AIProvider* m_provider{nullptr};
    bool m_busy{false};
    QString m_currentRequestId;

    QString m_apiUrl;
    QString m_apiKey;
    QString m_model;
    QString m_apiType;
    QString m_thinkingMode{QStringLiteral("off")};
    QJsonObject m_headers;
};

#endif // AICHATSUGGESTIONGENERATOR_H
