#include "AIChatSuggestionGenerator.h"
#include "AIChatHelper.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>

AIChatSuggestionGenerator::AIChatSuggestionGenerator(QObject* parent)
    : QObject(parent)
{
}

AIChatSuggestionGenerator::~AIChatSuggestionGenerator()
{
    cancel();
}

void AIChatSuggestionGenerator::setProvider(AIProvider* provider)
{
    if (m_provider && m_busy)
        cancel();
    m_provider = provider;
}

void AIChatSuggestionGenerator::setEndpoint(const QString& apiUrl, const QString& apiKey,
                                            const QString& model, const QString& apiType,
                                            const QJsonObject& headers)
{
    m_apiUrl = AIChatHelper::normalizeEndpointUrl(apiUrl, apiType);
    m_apiKey = apiKey;
    m_model = model;
    m_apiType = apiType;
    m_headers = headers;
}

bool AIChatSuggestionGenerator::isBusy() const
{
    return m_busy;
}

void AIChatSuggestionGenerator::cancel()
{
    if (!m_busy) return;
    // provider::simpleComplete 不支持 abort —— 标记取消，完成回调中丢弃结果
    m_busy = false;
    m_currentRequestId.clear();
}

QStringList AIChatSuggestionGenerator::parseSuggestions(QString text) const
{
    text = text.trimmed();
    // 去掉可能残留的 markdown 围栏
    if (text.startsWith(QStringLiteral("```"))) {
        int firstNl = text.indexOf('\n');
        if (firstNl > 0) text = text.mid(firstNl + 1);
        if (text.endsWith(QStringLiteral("```")))
            text.chop(3);
        text = text.trimmed();
    }
    QStringList out;
    // 首选：抽取首个 '[' 到最后一个 ']' 的 JSON 数组（模型可能输出前后缀说明）
    const int lb = text.indexOf('[');
    const int rb = text.lastIndexOf(']');
    if (lb >= 0 && rb > lb) {
        const QJsonDocument doc = QJsonDocument::fromJson(text.mid(lb, rb - lb + 1).toUtf8());
        const QJsonArray arr = doc.array();
        for (const auto& v : arr) {
            const QString s = v.toString().trimmed();
            if (!s.isEmpty()) out << s;
        }
    } else {
        // 兜底：模型未按 JSON 输出时按行取短行
        const auto lines = text.split('\n');
        for (QString line : lines) {
            line = line.trimmed();
            line.remove(QRegularExpression(QStringLiteral("^[\\-*\\d.\\s]+")));
            if (!line.isEmpty() && line.size() <= 100) out << line;
        }
    }
    while (out.size() > 4)
        out.removeLast();
    return out;
}

void AIChatSuggestionGenerator::generateSuggestions(const QString& requestId, const QString& digest)
{
    if (digest.trimmed().isEmpty()) {
        Q_EMIT failed(requestId, QStringLiteral("empty digest"));
        return;
    }
    if (!m_provider) {
        Q_EMIT failed(requestId, QStringLiteral("AI provider not set"));
        return;
    }
    if (m_apiUrl.isEmpty() || m_model.isEmpty()) {
        Q_EMIT failed(requestId, QStringLiteral("AI endpoint not configured"));
        return;
    }

    // 顶掉已有请求：旧请求结果静默丢弃（最新一轮的回答才是推荐的依据）
    if (m_busy)
        cancel();

    m_busy = true;
    m_currentRequestId = requestId;

    auto* provider = m_provider;
    SimpleCompleteRequest req;
    req.url = m_apiUrl;
    req.apiKey = m_apiKey;
    req.model = m_model;
    req.headers = m_headers;
    req.systemPrompt = QStringLiteral(
        "You generate follow-up message suggestions for an AI coding assistant chat.\n"
        "Based on the conversation below, write 2-4 short messages the USER would most "
        "likely send next (e.g. refine the result, apply it to another place, fix a "
        "related issue, or continue with the next step).\n"
        "Rules:\n"
        "1. Each suggestion is ONE short sentence: max 20 characters for Chinese, "
        "max 12 words otherwise.\n"
        "2. Written from the USER's perspective (imperative). No quotes, no numbering, no emoji.\n"
        "3. Reply in the SAME language as the conversation (Chinese in -> Chinese out).\n"
        "4. Output ONLY a JSON array of strings, e.g. [\"suggestion one\",\"suggestion two\"] — nothing else.\n");
    req.userContent = digest;
    req.maxTokens = 512;   // 思考型模型也留足预算，避免输出被截断为空
    req.thinkingMode = m_thinkingMode;

    // 每请求独立连接 + 回调校验 provider/m_busy，避免多 provider 切换时迟到结果串扰；
    // 先断旧连接再重连，防止按调用累积的旧 lambda 抢先消费迟到的重叠响应
    disconnect(provider, &AIProvider::simpleCompleteFinished, this, nullptr);
    connect(provider, &AIProvider::simpleCompleteFinished, this,
        [this, provider](bool ok, const QString& text, const QString& errorMessage){
            if (provider != m_provider || !m_busy) return;  // 已被 cancel 或 provider 已切换，丢弃
            onSimpleCompleteFinished(ok, text, errorMessage);
        });
    provider->simpleComplete(req);
}

void AIChatSuggestionGenerator::onSimpleCompleteFinished(bool ok, const QString& text, const QString& errorMessage)
{
    const QString reqId = m_currentRequestId;
    m_busy = false;
    m_currentRequestId.clear();

    if (!ok) {
        Q_EMIT failed(reqId, errorMessage);
        return;
    }

    const QStringList suggestions = parseSuggestions(text);
    if (suggestions.isEmpty()) {
        Q_EMIT failed(reqId, QStringLiteral("empty suggestions result"));
        return;
    }
    Q_EMIT finished(reqId, suggestions);
}
