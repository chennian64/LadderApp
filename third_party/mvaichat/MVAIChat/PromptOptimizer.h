#ifndef PROMPTOPTIMIZER_H
#define PROMPTOPTIMIZER_H

#include <QObject>
#include <QString>
#include <QPointer>
#include <QJsonObject>
#include "MVAIChat_global.h"

class QNetworkAccessManager;
class QNetworkReply;

/// 独立的 prompt 优化器：调用当前配置的大模型对用户输入的 prompt 进行优化重写。
///
/// 设计原则：
/// 1. 完全独立的请求路径，不接入 _streamController / _chatManager / chatHistory，
///    优化结果只通过 finished/failed 信号回传，不会污染聊天历史。
/// 2. 使用非流式（stream=false）请求，简化结果收集；超时上限 30 秒。
/// 3. 同一时间只允许一个进行中的请求，第二次调用会自动 abort 上一次。
/// 4. 仅依赖 OpenAI 兼容 / Anthropic Messages API（与项目其它请求路径一致）。
class MVAICHAT_EXPORT PromptOptimizer : public QObject
{
    Q_OBJECT
public:
    explicit PromptOptimizer(QObject* parent = nullptr);
    ~PromptOptimizer() override;

    /// 设置 API 端点。这些参数应该与 AIConfigManager 中的当前配置保持一致；
    /// 调用方负责在每次 optimize() 之前同步最新值。
    /// headers 为模型条目的自定义请求头（{session} 已由调用方替换）
    void setEndpoint(const QString& apiUrl, const QString& apiKey,
                     const QString& model, const QString& apiType,
                     const QJsonObject& headers = QJsonObject());

    /// 是否有进行中的请求
    bool isBusy() const;

    /// 取消当前请求（若有）。会触发 finished("", false, "aborted") 信号。
    void cancel();

    /// 发起一次优化请求。input 为用户原始 prompt；requestId 由调用方提供，
    /// 在结果信号中原样回传，便于前端区分请求批次。
    void optimize(const QString& requestId, const QString& input);

Q_SIGNALS:
    /// 优化成功完成
    void finished(const QString& requestId, const QString& optimizedPrompt);
    /// 优化失败（网络错误、超时、解析错误、用户取消）
    void failed(const QString& requestId, const QString& errorMessage);

private:
    QString buildSystemPrompt() const;
    QByteArray buildOpenAIBody(const QString& input) const;
    QByteArray buildResponsesBody(const QString& input) const;
    QByteArray buildAnthropicBody(const QString& input) const;
    void onReplyFinished();

    bool isAnthropicEndpoint() const;

    QNetworkAccessManager* m_nam{nullptr};
    QPointer<QNetworkReply> m_reply;

    QString m_apiUrl;
    QString m_apiKey;
    QString m_model;
    QString m_apiType;
    QJsonObject m_headers;

    QString m_currentRequestId;
};

#endif // PROMPTOPTIMIZER_H
