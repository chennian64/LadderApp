#include "PromptOptimizer.h"
#include "AIChatHelper.h"

#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSslConfiguration>
#include <QTimer>
#include <QUrl>

PromptOptimizer::PromptOptimizer(QObject* parent)
    : QObject(parent)
    , m_nam(new QNetworkAccessManager(this))
{
}

PromptOptimizer::~PromptOptimizer()
{
    cancel();
}

void PromptOptimizer::setEndpoint(const QString& apiUrl, const QString& apiKey,
                                  const QString& model, const QString& apiType,
                                  const QJsonObject& headers)
{
    m_apiUrl = AIChatHelper::normalizeEndpointUrl(apiUrl, apiType);
    m_apiKey = apiKey;
    m_model = model;
    m_apiType = apiType;
    m_headers = headers;
}

bool PromptOptimizer::isBusy() const
{
    return !m_reply.isNull();
}

void PromptOptimizer::cancel()
{
    if (m_reply) {
        QPointer<QNetworkReply> r = m_reply;
        m_reply = nullptr;
        if (r) {
            r->disconnect(this);
            r->abort();
            r->deleteLater();
        }
        const QString id = m_currentRequestId;
        m_currentRequestId.clear();
        Q_EMIT failed(id, QStringLiteral("aborted"));
    }
}

bool PromptOptimizer::isAnthropicEndpoint() const
{
    return m_apiType.compare(QStringLiteral("anthropic"), Qt::CaseInsensitive) == 0;
}

QString PromptOptimizer::buildSystemPrompt() const
{
    // 优化指令：让 LLM 帮用户把口语化、含糊的 prompt 改写得更清晰、结构化。
    // 严格要求只输出优化后的内容（不输出解释、前后缀、markdown 代码围栏）。
    return QStringLiteral(
        "You are a Prompt Rewriter assistant. Your sole task is to rewrite a user's "
        "raw prompt into a clearer, more specific, and more actionable instruction "
        "that can be sent to an AI coding/general assistant.\n\n"
        "Rules:\n"
        "1. Preserve the user's original intent and all concrete details (file paths, "
        "   class/function names, numbers, code snippets, error messages).\n"
        "2. Add structure: when helpful, break the request into bullet points or "
        "   numbered steps; clarify ambiguous pronouns; specify expected output format.\n"
        "3. Keep it concise — do NOT pad with filler or generic best-practice advice.\n"
        "4. Reply in the SAME language as the user's input (Chinese in -> Chinese out, "
        "   English in -> English out).\n"
        "5. Output ONLY the rewritten prompt text. No explanations, no markdown code "
        "   fences, no leading labels like \"Optimized:\" or \"Here is the rewritten\".\n");
}

QByteArray PromptOptimizer::buildOpenAIBody(const QString& input) const
{
    QJsonObject body;
    body[QStringLiteral("model")] = m_model;
    body[QStringLiteral("stream")] = false;
    body[QStringLiteral("temperature")] = 0.3;

    QJsonArray msgs;
    QJsonObject sys;
    sys[QStringLiteral("role")] = QStringLiteral("system");
    sys[QStringLiteral("content")] = buildSystemPrompt();
    msgs.append(sys);

    QJsonObject usr;
    usr[QStringLiteral("role")] = QStringLiteral("user");
    usr[QStringLiteral("content")] = input;
    msgs.append(usr);

    body[QStringLiteral("messages")] = msgs;
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

QByteArray PromptOptimizer::buildResponsesBody(const QString& input) const
{
    // 与主聊天 Responses API 构造一致（AIChatHelper::buildInitSummaryBody）
    QJsonObject body;
    body[QStringLiteral("model")] = m_model;
    body[QStringLiteral("stream")] = false;
    body[QStringLiteral("temperature")] = 0.3;
    body[QStringLiteral("instructions")] = buildSystemPrompt();
    body[QStringLiteral("max_output_tokens")] = 2048;

    QJsonArray inputArr;
    inputArr.append(QJsonObject{
        {QStringLiteral("role"), QStringLiteral("user")},
        {QStringLiteral("content"), input},
        {QStringLiteral("type"), QStringLiteral("message")}
    });
    body[QStringLiteral("input")] = inputArr;
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

QByteArray PromptOptimizer::buildAnthropicBody(const QString& input) const
{
    QJsonObject body;
    body[QStringLiteral("model")] = m_model;
    body[QStringLiteral("stream")] = false;
    body[QStringLiteral("max_tokens")] = 2048;
    body[QStringLiteral("temperature")] = 0.3;
    body[QStringLiteral("system")] = buildSystemPrompt();

    QJsonArray msgs;
    QJsonObject usr;
    usr[QStringLiteral("role")] = QStringLiteral("user");
    QJsonArray contentArr;
    QJsonObject txtBlk;
    txtBlk[QStringLiteral("type")] = QStringLiteral("text");
    txtBlk[QStringLiteral("text")] = input;
    contentArr.append(txtBlk);
    usr[QStringLiteral("content")] = contentArr;
    msgs.append(usr);

    body[QStringLiteral("messages")] = msgs;
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

void PromptOptimizer::optimize(const QString& requestId, const QString& input)
{
    if (input.trimmed().isEmpty()) {
        Q_EMIT failed(requestId, QStringLiteral("empty input"));
        return;
    }
    // apiKey 允许为空：本地模型无需鉴权，与主聊天路径一致
    if (m_apiUrl.isEmpty() || m_model.isEmpty()) {
        Q_EMIT failed(requestId, QStringLiteral("AI endpoint not configured"));
        return;
    }

    // 取消已有请求，但抑制其 cancel() 发出的 failed 信号（旧请求被新请求顶掉视为静默丢弃）
    if (m_reply) {
        QPointer<QNetworkReply> r = m_reply;
        m_reply = nullptr;
        m_currentRequestId.clear();
        if (r) {
            r->disconnect(this);
            r->abort();
            r->deleteLater();
        }
    }

    m_currentRequestId = requestId;

    const bool anthropic = isAnthropicEndpoint();
    QByteArray body;
    if (anthropic)
        body = buildAnthropicBody(input);
    else if (m_apiType.compare(QStringLiteral("openai-responses"), Qt::CaseInsensitive) == 0)
        body = buildResponsesBody(input);  // /responses 端点收 input 而非 messages
    else
        body = buildOpenAIBody(input);

    QNetworkRequest req((QUrl(m_apiUrl)));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("MVAIChat/1.0"));
    if (anthropic) {
        req.setRawHeader("x-api-key", m_apiKey.toUtf8());
        req.setRawHeader("anthropic-version", "2023-06-01");
    } else {
        if (!m_apiKey.isEmpty())
            req.setRawHeader("Authorization", ("Bearer " + m_apiKey).toUtf8());
    }
    // 模型条目自定义请求头（网关要求时缺失会直接 400）
    AIChatHelper::applyCustomHeaders(req, m_headers);
    req.setTransferTimeout(30000); // 30s

    if (m_apiUrl.startsWith(QStringLiteral("https"), Qt::CaseInsensitive)) {
        QSslConfiguration ssl;
        ssl.setPeerVerifyMode(QSslSocket::VerifyNone);
        ssl.setProtocol(QSsl::TlsV1_2OrLater);
        req.setSslConfiguration(ssl);
    }

    QNetworkReply* reply = m_nam->post(req, body);
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, &PromptOptimizer::onReplyFinished);
}

void PromptOptimizer::onReplyFinished()
{
    QNetworkReply* reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) return;

    // reply 可能不是当前 m_reply（已被新请求顶掉），此时静默丢弃
    if (m_reply != reply) {
        reply->deleteLater();
        return;
    }

    const QString reqId = m_currentRequestId;
    m_currentRequestId.clear();
    m_reply = nullptr;

    const QByteArray data = reply->readAll();
    const auto err = reply->error();
    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    reply->deleteLater();

    if (err != QNetworkReply::NoError) {
        QString msg;
        if (httpStatus > 0)
            msg = QStringLiteral("HTTP %1: %2").arg(httpStatus).arg(QString::fromUtf8(data.left(500)));
        else
            msg = reply->errorString();
        Q_EMIT failed(reqId, msg);
        return;
    }

    QJsonParseError pe{};
    const auto doc = QJsonDocument::fromJson(data, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        Q_EMIT failed(reqId, QStringLiteral("invalid JSON response"));
        return;
    }
    const auto root = doc.object();

    QString text;
    if (isAnthropicEndpoint()) {
        // Anthropic: { content: [ { type: "text", text: "..." } ] }
        const auto content = root.value(QStringLiteral("content")).toArray();
        for (const auto& v : content) {
            const auto blk = v.toObject();
            if (blk.value(QStringLiteral("type")).toString() == QStringLiteral("text")) {
                text += blk.value(QStringLiteral("text")).toString();
            }
        }
    } else if (m_apiType.compare(QStringLiteral("openai-responses"), Qt::CaseInsensitive) == 0) {
        // Responses API: { output: [ { type:"message", content:[{type:"output_text", text}] } ] }
        const auto output = root.value(QStringLiteral("output")).toArray();
        for (const auto& v : output) {
            const auto item = v.toObject();
            if (item.value(QStringLiteral("type")).toString() != QStringLiteral("message")) continue;
            const auto content = item.value(QStringLiteral("content")).toArray();
            for (const auto& c : content) {
                const auto blk = c.toObject();
                if (blk.value(QStringLiteral("type")).toString() == QStringLiteral("output_text"))
                    text += blk.value(QStringLiteral("text")).toString();
            }
        }
    } else {
        // OpenAI 兼容: { choices: [ { message: { content: "..." } } ] }
        const auto choices = root.value(QStringLiteral("choices")).toArray();
        if (!choices.isEmpty()) {
            const auto msg = choices.first().toObject().value(QStringLiteral("message")).toObject();
            text = msg.value(QStringLiteral("content")).toString();
            // 部分 reasoning 模型把答案放在 reasoning_content；若 content 为空则 fallback
            if (text.isEmpty())
                text = msg.value(QStringLiteral("reasoning_content")).toString();
        }
    }

    text = text.trimmed();
    // 去掉可能残留的 markdown 代码围栏
    if (text.startsWith(QStringLiteral("```"))) {
        int firstNl = text.indexOf('\n');
        if (firstNl > 0) text = text.mid(firstNl + 1);
        if (text.endsWith(QStringLiteral("```")))
            text.chop(3);
        text = text.trimmed();
    }

    if (text.isEmpty()) {
        Q_EMIT failed(reqId, QStringLiteral("empty optimized result"));
        return;
    }
    Q_EMIT finished(reqId, text);
}
