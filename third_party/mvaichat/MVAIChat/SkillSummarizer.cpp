#include "SkillSummarizer.h"
#include "AIChatHelper.h"
#include "PartialJsonParser.h"

#include <QJsonDocument>

SkillSummarizer::SkillSummarizer(QObject* parent)
    : QObject(parent)
{
}

SkillSummarizer::~SkillSummarizer()
{
    cancel();
}

void SkillSummarizer::setProvider(AIProvider* provider)
{
    if (m_provider && m_busy)
        cancel();
    m_provider = provider;
}

void SkillSummarizer::setEndpoint(const QString& apiUrl, const QString& apiKey,
                                  const QString& model, const QString& apiType,
                                  const QJsonObject& headers)
{
    m_apiUrl = AIChatHelper::normalizeEndpointUrl(apiUrl, apiType);
    m_apiKey = apiKey;
    m_model = model;
    m_apiType = apiType;
    m_headers = headers;
}

bool SkillSummarizer::isBusy() const
{
    return m_busy;
}

void SkillSummarizer::cancel()
{
    if (!m_busy) return;
    // provider::simpleComplete 不支持 abort -- 标记取消，完成回调中丢弃结果
    m_busy = false;
    m_currentRequestId.clear();
}

QJsonObject SkillSummarizer::parseSkillJson(QString text) const
{
    text = text.trimmed();
    // 去掉 markdown 围栏
    if (text.startsWith(QStringLiteral("```"))) {
        int firstNl = text.indexOf('\n');
        if (firstNl > 0) text = text.mid(firstNl + 1);
        if (text.endsWith(QStringLiteral("```"))) text.chop(3);
        text = text.trimmed();
    }
    QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8());
    if (doc.isNull()) {
        QString fixed;
        doc = PartialJsonParser::parseWithRepair(text, fixed);
    }
    return doc.object();
}

void SkillSummarizer::summarize(const QString& requestId, const QString& digest)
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
        "You distill a recorded AI-agent tool trace into a reusable skill.\n"
        "Input: the user's request(s) and the sequence of tool calls (name, args, result summary) "
        "that successfully accomplished the task.\n"
        "Output ONLY a JSON object (no markdown, no commentary) with:\n"
        "{\n"
        "  \"name\": \"short-kebab-case-id\" (a-zA-Z0-9_- , max 64 chars),\n"
        "  \"description\": \"one or two sentences: WHEN to use this skill (the user-intent trigger), same language as the conversation\",\n"
        "  \"prompt\": \"step-by-step workflow in markdown. Parameterize concrete values into placeholders like <model-name>, <file-path>, <threshold> so the skill generalizes. Keep tool call order and key argument shapes. Omit secrets/keys/absolute paths that are specific to the recorded run.\",\n"
        "  \"tools\": [\"distinct tool names actually used, in order of first use\"]\n"
        "}\n"
        "Rules:\n"
        "1. Generalize: the skill must work for similar requests, not only the exact recorded one.\n"
        "2. Never include API keys, passwords, or tokens in any field.\n"
        "3. Reply in the SAME language as the user requests for description/prompt (Chinese in -> Chinese out).\n");
    req.userContent = digest;
    req.maxTokens = 4096;
    // 默认 off；reasoning-only 模型不支持 off 时由调用方经 setThinkingMode 传入最低合法档
    req.thinkingMode = m_thinkingMode;

    // 先断旧连接再重连：连接按调用累积会让迟到结果被最老 lambda 抢先消费
    disconnect(provider, &AIProvider::simpleCompleteFinished, this, nullptr);
    connect(provider, &AIProvider::simpleCompleteFinished, this,
        [this, provider](bool ok, const QString& text, const QString& errorMessage){
            if (provider != m_provider || !m_busy) return;
            onSimpleCompleteFinished(ok, text, errorMessage);
        });
    provider->simpleComplete(req);
}

void SkillSummarizer::onSimpleCompleteFinished(bool ok, const QString& text, const QString& errorMessage)
{
    const QString reqId = m_currentRequestId;
    m_busy = false;
    m_currentRequestId.clear();

    if (!ok) {
        Q_EMIT failed(reqId, errorMessage);
        return;
    }

    QJsonObject skill = parseSkillJson(text);
    if (skill.isEmpty()) {
        Q_EMIT failed(reqId, QStringLiteral("model did not return valid JSON"));
        return;
    }
    Q_EMIT finished(reqId, skill);
}
