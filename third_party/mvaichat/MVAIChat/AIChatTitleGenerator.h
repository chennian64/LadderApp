#ifndef AICHTITLEGENERATOR_H
#define AICHTITLEGENERATOR_H

#include <QObject>
#include <QString>
#include <QPointer>
#include "AIProvider.h"
#include "MVAIChat_global.h"

/// 对话标题生成器：第一轮回答完成后，调用当前配置的大模型为对话生成简短标题。
///
/// 设计原则：
/// 1. 非流式请求走 AIProvider::simpleComplete（复用各 provider 的协议处理：
///    instructions/input、reasoning 映射、字段兼容与兜底解析），不接入
///    _streamController，不污染聊天历史，结果只通过 finished/failed 信号回传。
/// 2. 同一时间只允许一个请求；进行中再次调用会先 cancel 旧请求，旧结果丢弃
///    （多会话第一轮几乎同时完成的场景，由调用方的 pending 队列兜底重试）。
/// 3. 调用方需按会话 apiType 设置对应 provider（setProvider），
///    endpoint 取发起会话的 per-session 快照（setEndpoint 仅作日志/校验）。
/// 4. 超时由 provider 内部 transferTimeout（默认 30s）保证；失败由调用方静默忽略。
class MVAICHAT_EXPORT AIChatTitleGenerator : public QObject
{
    Q_OBJECT
public:
    explicit AIChatTitleGenerator(QObject* parent = nullptr);
    ~AIChatTitleGenerator() override;

    /// 设置负责网络请求的 provider（按发起会话的 apiType 选择传入）
    void setProvider(AIProvider* provider);

    /// 记录 endpoint（仅透传给 provider；调用方从发起会话的 per-session 快照读取）。
    /// headers 为模型条目的自定义请求头（{session} 已由调用方替换）
    void setEndpoint(const QString& apiUrl, const QString& apiKey,
                     const QString& model, const QString& apiType,
                     const QJsonObject& headers = QJsonObject());

    /// 辅助请求思考模式：调用方按模型支持列表传入（默认 off；
    /// reasoning-only 模型不支持 off，由 AIConfigManager::auxRequestThinkingMode 解析）
    void setThinkingMode(const QString& m) { m_thinkingMode = m; }

    bool isBusy() const;

    /// 取消当前请求（若有）：结果将被丢弃，不再发送 finished/failed
    void cancel();

    /// 发起一次标题生成请求。digest 为对话摘要文本；requestId 由调用方提供，
    /// 在结果信号中原样回传。
    void generateTitle(const QString& requestId, const QString& digest);

Q_SIGNALS:
    void finished(const QString& requestId, const QString& title);
    void failed(const QString& requestId, const QString& errorMessage);

private:
    void onSimpleCompleteFinished(bool ok, const QString& text, const QString& errorMessage);
    QString cleanTitleText(QString text) const;

    AIProvider* m_provider{nullptr};
    bool m_busy{false};
    QString m_currentRequestId;

    // endpoint 记录（日志/调试用）
    QString m_apiUrl;
    QString m_apiKey;
    QString m_model;
    QString m_apiType;
    QString m_thinkingMode{QStringLiteral("off")};
    QJsonObject m_headers;
};

#endif // AICHTITLEGENERATOR_H