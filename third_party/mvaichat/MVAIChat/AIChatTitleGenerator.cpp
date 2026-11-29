#include "AIChatTitleGenerator.h"
#include "AIChatHelper.h"

#include <QRegularExpression>
#include <QUrl>

AIChatTitleGenerator::AIChatTitleGenerator(QObject* parent)
    : QObject(parent)
{
}

AIChatTitleGenerator::~AIChatTitleGenerator()
{
    cancel();
}

void AIChatTitleGenerator::setProvider(AIProvider* provider)
{
    if (m_provider && m_busy)
        cancel();
    m_provider = provider;
}

void AIChatTitleGenerator::setEndpoint(const QString& apiUrl, const QString& apiKey,
                                       const QString& model, const QString& apiType,
                                       const QJsonObject& headers)
{
    m_apiUrl = AIChatHelper::normalizeEndpointUrl(apiUrl, apiType);
    m_apiKey = apiKey;
    m_model = model;
    m_apiType = apiType;
    m_headers = headers;
}

bool AIChatTitleGenerator::isBusy() const
{
    return m_busy;
}

void AIChatTitleGenerator::cancel()
{
    if (!m_busy) return;
    // provider::simpleComplete 不支持 abort —— 标记取消，完成回调中丢弃结果
    m_busy = false;
    m_currentRequestId.clear();
}

QString AIChatTitleGenerator::cleanTitleText(QString text) const
{
    text = text.trimmed();
    // 去掉可能残留的 markdown 围栏与首尾引号
    if (text.startsWith(QStringLiteral("```"))) {
        int firstNl = text.indexOf('\n');
        if (firstNl > 0) text = text.mid(firstNl + 1);
        if (text.endsWith(QStringLiteral("```")))
            text.chop(3);
        text = text.trimmed();
    }
    // 单反斜杠 \u201c 由 C++ 编译器转成真正 Unicode 字符，QRegularExpression(PCRE2)
    // 不接受 \u 字面转义
    text.remove(QRegularExpression(QStringLiteral("^[\"'\u201c\u2018]+|[\"'\u201d\u2019]+$")));
    return text.trimmed();
}

void AIChatTitleGenerator::generateTitle(const QString& requestId, const QString& digest)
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

    // 顶掉已有请求：旧请求结果静默丢弃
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
        "You are a chat-title generator. Write a short, concise title (max 30 "
        "characters) that summarizes the USER'S main goal in the conversation below.\n"
        "Rules:\n"
        "1. Base the title on the user's intent, not the assistant's replies.\n"
        "2. No quotes, no trailing punctuation, no markdown, no language prefix.\n"
        "3. Reply in the SAME language as the conversation (Chinese in -> Chinese out).\n"
        "4. Output ONLY the title text — nothing else.\n");
    req.userContent = digest;
    req.maxTokens = 512;   // 思考型模型也留足预算，避免输出被截断为空
    // 默认 off（省 token 且防截断）；reasoning-only 模型不支持 off 时由调用方
    // 经 setThinkingMode 传入最低合法档，否则服务端返回 [1210] 400
    req.thinkingMode = m_thinkingMode;

    // 每请求独立连接 + 回调校验 provider/m_busy，避免多 provider 切换时迟到结果串扰。
    // 连接按调用次数累积且从不断开：同一 provider 上有多个在途 simpleComplete（如
    // SkillSummarizer 共享实例）时，迟到结果会被最老的仍满足 guard 的连接抢先消费、
    // 记到当前 requestId 头上 —— 先断开本对象对该 provider 的旧连接再重连。
    disconnect(provider, &AIProvider::simpleCompleteFinished, this, nullptr);
    connect(provider, &AIProvider::simpleCompleteFinished, this,
        [this, provider](bool ok, const QString& text, const QString& errorMessage){
            if (provider != m_provider || !m_busy) return;  // 已被 cancel 或 provider 已切换，丢弃
            onSimpleCompleteFinished(ok, text, errorMessage);
        });
    provider->simpleComplete(req);
}

void AIChatTitleGenerator::onSimpleCompleteFinished(bool ok, const QString& text, const QString& errorMessage)
{
    const QString reqId = m_currentRequestId;
    m_busy = false;
    m_currentRequestId.clear();

    if (!ok) {
        Q_EMIT failed(reqId, errorMessage);
        return;
    }

    const QString title = cleanTitleText(text);
    if (title.isEmpty()) {
        Q_EMIT failed(reqId, QStringLiteral("empty title result"));
        return;
    }
    Q_EMIT finished(reqId, title);
}