#include "MemoryMaintainer.h"
#include "UserDataRoot.h"
#ifndef MEMORY_MAINTAINER_SELF_TEST  // self-test 单文件编译不链接 AIChatHelper（其头文件依赖 MarkdownRender）
#include "AIChatHelper.h"
#endif

#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSslConfiguration>
#include <QSslSocket>
#include <QRegularExpression>
#include <QUrl>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QStandardPaths>
#include <QTemporaryFile>

#include "Config.hpp"

MemoryMaintainer::MemoryMaintainer(QObject* parent)
    : QObject(parent)
    , m_nam(new QNetworkAccessManager(this))
{
}

MemoryMaintainer::~MemoryMaintainer()
{
    cancel();
}

void MemoryMaintainer::setEndpoint(const QString& apiUrl, const QString& apiKey,
                                   const QString& model, const QString& apiType,
                                   const QJsonObject& headers)
{
    // 必须与主对话链路一致地规范化端点（补齐 /v1/chat/completions 等）：
    // 用户配置的非标准代理地址（如 https://xxx/zen/go）若不规范化，
    // 直接 post 会 404 → failed 静默 → 记忆永不写入（曾踩过此坑）。
#ifndef MEMORY_MAINTAINER_SELF_TEST  // self-test 单文件编译不链接 AIChatHelper
    m_apiUrl = AIChatHelper::normalizeEndpointUrl(apiUrl, apiType);
#else
    m_apiUrl = apiUrl;
#endif
    m_apiKey = apiKey;
    m_model = model;
    m_apiType = apiType;
    m_headers = headers;
}

bool MemoryMaintainer::isBusy() const
{
    return !m_reply.isNull();
}

void MemoryMaintainer::cancel()
{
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
}

bool MemoryMaintainer::isAnthropicEndpoint() const
{
    return m_apiType.compare(QStringLiteral("anthropic"), Qt::CaseInsensitive) == 0;
}

static QString maintainerSystemPrompt(const QStringList& scopes)
{
    // 只描述本次请求的记忆域：模型只需返回这些键，提示词也随域裁剪（bot 域仅当
    // 会话绑定了 bot 时才出现，未绑 bot 的老会话提示词与改造前语义一致）。
    const bool hasGlobal = scopes.contains(QStringLiteral("global"));
    const bool hasProject = scopes.contains(QStringLiteral("project"));
    const bool hasBot = scopes.contains(QStringLiteral("bot"));
    const bool hasTeam = scopes.contains(QStringLiteral("team"));

    QStringList scopeDesc;
    if (hasGlobal)
        scopeDesc << QStringLiteral(
            "global = stable facts about the user (preferences, habits, recurring requests)");
    if (hasProject)
        scopeDesc << QStringLiteral(
            "project = stable facts about the current project (conventions, decisions, pitfalls)");
    if (hasBot)
        scopeDesc << QStringLiteral(
            "bot = stable facts about THIS assistant persona (its user-facing role, tone, "
            "long-term duties, and standing preferences the user expressed for it)");
    if (hasTeam)
        scopeDesc << QStringLiteral(
            "team = stable facts every bot on the team needs (how the user wants work "
            "delivered team-wide, shared conventions, cross-bot agreements)");

    QStringList keys;
    if (hasGlobal) keys << QStringLiteral("global");
    if (hasProject) keys << QStringLiteral("project");
    if (hasBot) keys << QStringLiteral("bot");
    if (hasTeam) keys << QStringLiteral("team");

    QString s;
    s += QStringLiteral("You maintain long-term memory files for an AI coding assistant:\n");
    s += scopeDesc.join(QStringLiteral(";\n")) + QStringLiteral(".\n\n");
    s += QStringLiteral(
        "You will receive the current memory file contents (wrapped in <memory scope=\"...\"> "
        "markers) and a conversation excerpt since the last summary.\n"
        "Extract NEW stable, reusable facts not already covered by existing memory. "
        "Ignore one-off instructions, secrets, credentials and transient details.\n\n"
        "Reply with ONLY a JSON object, no markdown fences, no explanation:\n{");
    QStringList example;
    for (const QString& k : keys)
        example << QStringLiteral("\"%1\": {\"append\": \"...\", \"remove\": [\"...\"]}").arg(k);
    s += example.join(QStringLiteral(", "));
    s += QStringLiteral("}\n"
        "Rules:\n"
        "1. Either scope may be omitted, or both its fields empty, when nothing to change there.\n"
        "2. \"append\": short markdown list entries (\"- ...\"), single-line, self-contained, "
        "concise, in the language of the conversation. Appended to the file.\n"
        "3. \"remove\": exact single lines as they currently appear in the file that are stale "
        "or superseded and should be deleted. To revise an entry, remove the old line AND "
        "append the new version. Never list lines that are not verbatim single lines of the file.\n"
        "4. Never repeat entries that already exist; deduplicate against the memory contents shown.\n");
    return s;
}

QByteArray MemoryMaintainer::buildOpenAIBody(const QString& digest) const
{
    QJsonObject body;
    body[QStringLiteral("model")] = m_model;
    body[QStringLiteral("stream")] = false;
    body[QStringLiteral("temperature")] = 0.2;
    body[QStringLiteral("max_tokens")] = 800;

    QJsonArray msgs;
    QJsonObject sys;
    sys[QStringLiteral("role")] = QStringLiteral("system");
    sys[QStringLiteral("content")] = maintainerSystemPrompt(m_scopes);
    msgs.append(sys);

    QJsonObject usr;
    usr[QStringLiteral("role")] = QStringLiteral("user");
    usr[QStringLiteral("content")] = digest;
    msgs.append(usr);

    body[QStringLiteral("messages")] = msgs;
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

QByteArray MemoryMaintainer::buildResponsesBody(const QString& digest) const
{
    // 与主聊天 Responses API 构造一致（AIChatHelper::buildInitSummaryBody）
    QJsonObject body;
    body[QStringLiteral("model")] = m_model;
    body[QStringLiteral("stream")] = false;
    body[QStringLiteral("temperature")] = 0.2;
    body[QStringLiteral("instructions")] = maintainerSystemPrompt(m_scopes);
    body[QStringLiteral("max_output_tokens")] = 800;

    QJsonArray input;
    input.append(QJsonObject{
        {QStringLiteral("role"), QStringLiteral("user")},
        {QStringLiteral("content"), digest},
        {QStringLiteral("type"), QStringLiteral("message")}
    });
    body[QStringLiteral("input")] = input;
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

QByteArray MemoryMaintainer::buildAnthropicBody(const QString& digest) const
{
    QJsonObject body;
    body[QStringLiteral("model")] = m_model;
    body[QStringLiteral("stream")] = false;
    body[QStringLiteral("max_tokens")] = 800;
    body[QStringLiteral("temperature")] = 0.2;
    body[QStringLiteral("system")] = maintainerSystemPrompt(m_scopes);

    QJsonArray msgs;
    QJsonObject usr;
    usr[QStringLiteral("role")] = QStringLiteral("user");
    QJsonArray contentArr;
    QJsonObject txtBlk;
    txtBlk[QStringLiteral("type")] = QStringLiteral("text");
    txtBlk[QStringLiteral("text")] = digest;
    contentArr.append(txtBlk);
    usr[QStringLiteral("content")] = contentArr;
    msgs.append(usr);

    body[QStringLiteral("messages")] = msgs;
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

void MemoryMaintainer::maintain(const QString& requestId, const QString& digest)
{
    // 旧签名保留转发：Phase 0 之前只有 global/project 两个域
    maintain(requestId, digest,
             QStringList{QStringLiteral("global"), QStringLiteral("project")});
}

void MemoryMaintainer::maintain(const QString& requestId, const QString& digest,
                                const QStringList& scopes)
{
    // 空列表回落到旧行为；m_scopes 必须在 build*Body 之前就位（提示词按域裁剪）
    m_scopes = scopes.isEmpty()
        ? QStringList{QStringLiteral("global"), QStringLiteral("project")}
        : scopes;

    if (digest.trimmed().isEmpty()) {
        Q_EMIT failed(requestId, QStringLiteral("empty digest"));
        return;
    }
    // apiKey 允许为空：本地模型无需鉴权，与主聊天路径一致
    if (m_apiUrl.isEmpty() || m_model.isEmpty()) {
        Q_EMIT failed(requestId, QStringLiteral("AI endpoint not configured"));
        return;
    }

    // 顶掉已有请求，旧请求的 failed 信号静默丢弃（调用方以 per-session 队列串行喂入）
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
        body = buildAnthropicBody(digest);
    else if (m_apiType.compare(QStringLiteral("openai-responses"), Qt::CaseInsensitive) == 0)
        body = buildResponsesBody(digest);  // /responses 端点收 input 而非 messages
    else
        body = buildOpenAIBody(digest);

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
#ifndef MEMORY_MAINTAINER_SELF_TEST  // self-test 单文件编译不链接 AIChatHelper
    // 模型条目自定义请求头（网关要求时缺失会直接 400 → 记忆永不写入）
    AIChatHelper::applyCustomHeaders(req, m_headers);
#endif
    req.setTransferTimeout(30000); // 30s

    if (m_apiUrl.startsWith(QStringLiteral("https"), Qt::CaseInsensitive)) {
        QSslConfiguration ssl;
        ssl.setPeerVerifyMode(QSslSocket::VerifyNone);
        ssl.setProtocol(QSsl::TlsV1_2OrLater);
        req.setSslConfiguration(ssl);
    }

    QNetworkReply* reply = m_nam->post(req, body);
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, &MemoryMaintainer::onReplyFinished);
}

void MemoryMaintainer::onReplyFinished()
{
    QNetworkReply* reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) return;

    // reply 可能不是当前 m_reply（已被新请求顶掉），静默丢弃
    if (m_reply != reply) {
        reply->deleteLater();
        return;
    }

    const QString reqId = m_currentRequestId;
    m_currentRequestId.clear();
    m_reply = nullptr;

    const QByteArray data = reply->readAll();
    const auto err = reply->error();
    reply->deleteLater();

    if (err != QNetworkReply::NoError) {
        Q_EMIT failed(reqId, reply->errorString());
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
        const auto content = root.value(QStringLiteral("content")).toArray();
        for (const auto& v : content) {
            const auto blk = v.toObject();
            if (blk.value(QStringLiteral("type")).toString() == QStringLiteral("text"))
                text += blk.value(QStringLiteral("text")).toString();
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
        const auto choices = root.value(QStringLiteral("choices")).toArray();
        if (!choices.isEmpty()) {
            const auto msg = choices.first().toObject().value(QStringLiteral("message")).toObject();
            text = msg.value(QStringLiteral("content")).toString();
            if (text.isEmpty())
                text = msg.value(QStringLiteral("reasoning_content")).toString();
        }
    }

    MemoryUpdate globalUpdate, projectUpdate, botUpdate, teamUpdate;
    if (!parseSummaryResponse(text.toUtf8(), &globalUpdate, &projectUpdate, &botUpdate, &teamUpdate)) {
        Q_EMIT failed(reqId, QStringLiteral("unparseable summary response"));
        return;
    }
    // 只回传本次请求的域：未请求的域即使模型多返回了也不写（防止未绑 bot 的会话凭空
    // 生成 bots/<id>/MEMORY.md）
    QHash<QString, MemoryUpdate> updates;
    if (m_scopes.contains(QStringLiteral("global")))  updates.insert(QStringLiteral("global"), globalUpdate);
    if (m_scopes.contains(QStringLiteral("project"))) updates.insert(QStringLiteral("project"), projectUpdate);
    if (m_scopes.contains(QStringLiteral("bot")))     updates.insert(QStringLiteral("bot"), botUpdate);
    if (m_scopes.contains(QStringLiteral("team")))    updates.insert(QStringLiteral("team"), teamUpdate);
    Q_EMIT finished(reqId, globalUpdate, projectUpdate);   // 旧签名消费者（若有）保持可用
    Q_EMIT finishedScoped(reqId, updates);
}

static void parseScopeUpdate(const QJsonValue& scope, MemoryUpdate* update)
{
    if (!update) return;
    update->remove.clear();  // 每次解析都重置，防止残留上一轮结果
    if (scope.isString()) {
        // v1 兼容：纯字符串视为 append
        update->append = scope.toString().trimmed();
        return;
    }
    if (!scope.isObject()) return;
    const auto obj = scope.toObject();
    update->append = obj.value(QStringLiteral("append")).toString().trimmed();
    const auto removes = obj.value(QStringLiteral("remove")).toArray();
    for (const auto& v : removes) {
        const QString line = v.toString().trimmed();
        if (!line.isEmpty())
            update->remove << line;
    }
}

bool MemoryMaintainer::parseSummaryResponse(const QByteArray& data,
                                            MemoryUpdate* globalUpdate,
                                            MemoryUpdate* projectUpdate,
                                            MemoryUpdate* botUpdate,
                                            MemoryUpdate* teamUpdate)
{
    QString text = QString::fromUtf8(data).trimmed();
    // 剥 markdown 围栏
    if (text.startsWith(QStringLiteral("```"))) {
        int firstNl = text.indexOf('\n');
        if (firstNl > 0) text = text.mid(firstNl + 1);
        if (text.endsWith(QStringLiteral("```")))
            text.chop(3);
        text = text.trimmed();
    }

    const QByteArray json = text.toUtf8();
    QJsonParseError pe{};
    QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    // 容错：模型偶发在 JSON 前后夹带说明文字 → 截取首尾花括号区间
    if (pe.error != QJsonParseError::NoError) {
        const int first = json.indexOf('{');
        const int last = json.lastIndexOf('}');
        if (first >= 0 && last > first) {
            doc = QJsonDocument::fromJson(json.mid(first, last - first + 1), &pe);
        }
    }
    if (pe.error != QJsonParseError::NoError || !doc.isObject())
        return false;

    const auto root = doc.object();
    parseScopeUpdate(root.value(QStringLiteral("global")), globalUpdate);
    parseScopeUpdate(root.value(QStringLiteral("project")), projectUpdate);
    parseScopeUpdate(root.value(QStringLiteral("bot")), botUpdate);
    parseScopeUpdate(root.value(QStringLiteral("team")), teamUpdate);
    return true;
}

QString MemoryMaintainer::memoryPathForScope(const QString& scope,
                                             const QString& botId,
                                             const QString& projectDir)
{
    // 全局记忆按活跃用户隔离（唯一口径见 UserDataRoot.h，与 PromptComposer::loadMemory /
    // BotRegistry::configPath 同源）
    const QString memRoot = MVUserData::resolvedRoot();
    if (scope == QStringLiteral("global"))
        return memRoot + QStringLiteral("/memory.md");
    if (scope == QStringLiteral("project"))
        return projectDir.isEmpty() ? QString() : projectDir + QStringLiteral("/.memory.md");
    if (scope == QStringLiteral("bot"))
        return botId.isEmpty()
            ? QString()
            : memRoot + QStringLiteral("/bots/") + botId + QStringLiteral("/MEMORY.md");
    // team 域（Personal Agent · Phase 2）：全员 bot 共享的长期记忆，写入权限由调用方校验
    if (scope == QStringLiteral("team"))
        return memRoot + QStringLiteral("/team/MEMORY.md");
    return QString();
}

bool MemoryMaintainer::applyUpdate(const QString& path, const MemoryUpdate& update)
{
    // remove 为精确整行删除：读全文按行过滤，避免误删包含匹配的行
    if (!update.remove.isEmpty()) {
        QFile f(path);
        if (f.exists()) {
            if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
            const QString text = QString::fromUtf8(f.readAll());
            f.close();
            const QStringList kept = [&] {
                QStringList out;
                const auto lines = text.split(QLatin1Char('\n'));
                for (const QString& line : lines) {
                    const QString t = line.trimmed();
                    bool drop = false;
                    for (const QString& r : update.remove) {
                        if (t == r) { drop = true; break; }
                    }
                    if (!drop) out << line;
                }
                return out;
            }();
            if (!f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) return false;
            f.write(kept.join(QLatin1Char('\n')).toUtf8());
            f.close();
        }
    }

    const QString frag = update.append.trimmed();
    if (frag.isEmpty()) return true;
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) return false;

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) return false;
    if (f.size() > 0) f.write("\n\n");
    const QByteArray bytes = frag.toUtf8();
    const qint64 written = f.write(bytes);
    f.close();
    return written == bytes.size();
}

// ── Phase 1 memory entry/file limits (docs/personal-agent/02-Phase1 §1.1) ──

static constexpr int kMaxMemoryEntryChars = 300;    // single entry
static constexpr int kMaxMemoryFileChars  = 4000;   // memory.md / MEMORY.md
static constexpr int kMaxTopicFileChars   = 16000;  // topics/<topic>.md

// Refuse credential-looking entries: secrets must never reach long-term memory
// (covers both model slips and copied user text).
static bool memoryEntryLooksLikeSecret(const QString& entry)
{
    static const QRegularExpression re(QStringLiteral(
        "api[_-]?key|token|secret|password|passwd|access[_-]?key|Bearer\\s+\\S{8}"),
        QRegularExpression::CaseInsensitiveOption);
    return re.match(entry).hasMatch();
}

// Topic files under topics/ get the larger cap (16000); plain memory files 4000.
static int memoryFileCharLimit(const QString& path)
{
    return (path.contains(QStringLiteral("/topics/"))
            || path.contains(QStringLiteral("\\topics\\")))
        ? kMaxTopicFileChars : kMaxMemoryFileChars;
}

// Content length in characters, not bytes: a CJK char is 3 bytes in UTF-8, so
// QString::size() is what matches the documented limits.
static int memoryFileChars(const QString& path)
{
    QFile f(path);
    if (!f.exists()) return 0;
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return -1;
    const QString text = QString::fromUtf8(f.readAll());
    f.close();
    return text.size();
}

bool MemoryMaintainer::entryWithinLimits(const QString& entry, QString* errorOut)
{
    const QString e = entry.trimmed();
    if (e.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("memory entry is empty");
        return false;
    }
    if (e.size() > kMaxMemoryEntryChars) {
        if (errorOut) *errorOut = QStringLiteral(
            "memory entry is %1 chars, over the %2-char limit; "
            "split it into shorter single facts").arg(e.size()).arg(kMaxMemoryEntryChars);
        return false;
    }
    if (memoryEntryLooksLikeSecret(e)) {
        if (errorOut) *errorOut = QStringLiteral(
            "refused: the entry looks like a credential (key/token/password). "
            "Long-term memory never stores secrets.");
        return false;
    }
    return true;
}

bool MemoryMaintainer::fileWithinLimits(const QString& path, QString* errorOut)
{
    return fileWithinLimits(path, QString(), errorOut);
}

bool MemoryMaintainer::fileWithinLimits(const QString& path, const QString& pendingEntry,
                                        QString* errorOut)
{
    const int limit = memoryFileCharLimit(path);
    const int current = memoryFileChars(path);
    if (current < 0) {
        if (errorOut) *errorOut = QStringLiteral("cannot read memory file: %1").arg(path);
        return false;
    }
    const QString pending = pendingEntry.trimmed();
    // Append semantics: a non-empty file gets a blank-line separator first (see applyUpdate)
    const int projected = current
        + (pending.isEmpty() ? 0 : pending.size() + (current > 0 ? 2 : 0));
    if (projected > limit) {
        if (errorOut) *errorOut = QStringLiteral(
            "memory file would reach %1 chars, over the %2-char limit (%3 now); "
            "remove stale entries with forget, or put details into a topic file")
            .arg(projected).arg(limit).arg(current);
        return false;
    }
    return true;
}

int MemoryMaintainer::countEntries(const QString& path)
{
    QFile f(path);
    if (!f.exists()) return 0;
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return 0;
    const QString text = QString::fromUtf8(f.readAll());
    f.close();
    int n = 0;
    for (const QString& raw : text.split(QLatin1Char('\n'))) {
        const QString t = raw.trimmed();
        if (t.isEmpty() || t.startsWith(QLatin1Char('#'))) continue;  // headings/blank lines don't count
        ++n;
    }
    return n;
}

// ponytail: 自检（仅当定义了 MEMORY_MAINTAINER_SELF_TEST 时编译为可执行入口）。
// 运行方式（需 Qt6 开发环境）：
//   moc MemoryMaintainer.h -o moc_MemoryMaintainer.cpp
//   g++ -std=c++17 -fPIC -DMEMORY_MAINTAINER_SELF_TEST MemoryMaintainer.cpp \
//       moc_MemoryMaintainer.cpp -I<Qt include> -L<Qt lib> -lQt6Core -o memorytest && ./memorytest
// 生产构建不定义该宏，main 不参与编译。
#ifdef MEMORY_MAINTAINER_SELF_TEST
#include <cstdio>
#include <cassert>
int main()
{
    MemoryUpdate g, p;
    // v2 格式
    assert(MemoryMaintainer::parseSummaryResponse(
        R"({"global":{"append":"- user prefers dark theme","remove":["- user likes light theme"]},"project":{"append":"- use spaces not tabs"}})",
        &g, &p));
    assert(g.append == "- user prefers dark theme" && g.remove.size() == 1);
    assert(g.remove.first() == "- user likes light theme");
    assert(p.append == "- use spaces not tabs" && p.remove.isEmpty());

    // v1 兼容格式（纯字符串 = append）
    assert(MemoryMaintainer::parseSummaryResponse(
        R"({"global":"- keep it","project":""})", &g, &p));
    assert(g.append == "- keep it" && g.remove.isEmpty());
    assert(p.isEmpty());

    // 围栏 + 前后夹带说明文字
    assert(MemoryMaintainer::parseSummaryResponse(
        "Sure!\n```json\n{\"global\":{\"append\":\"- a\"}}\n```\nHope that helps.",
        &g, &p));
    assert(g.append == "- a");

    // bot 域（Phase 0 新增）：四参重载解析第三个域，未出现的域为空
    MemoryUpdate b;
    assert(MemoryMaintainer::parseSummaryResponse(
        R"({"global":{"append":"- g"},"project":{"append":"- p"},"bot":{"append":"- b","remove":["- old"]}})",
        &g, &p, &b));
    assert(g.append == "- g" && p.append == "- p");
    assert(b.append == "- b" && b.remove.size() == 1);
    assert(MemoryMaintainer::parseSummaryResponse(R"({"global":{"append":"- g"}})", &g, &p, &b));
    assert(b.isEmpty());

    // 非 JSON 拒绝
    assert(!MemoryMaintainer::parseSummaryResponse("this is not json", &g, &p));

    // applyUpdate：追加 + 精确整行删除（不误删包含匹配的行）
    QTemporaryFile tf;
    assert(tf.open());
    const QString path = tf.fileName();
    MemoryUpdate u1; u1.append = "- first";
    assert(MemoryMaintainer::applyUpdate(path, u1));
    MemoryUpdate u2; u2.append = "- second";
    assert(MemoryMaintainer::applyUpdate(path, u2));
    MemoryUpdate u3; u3.remove << "- first" << "- never-existed";
    assert(MemoryMaintainer::applyUpdate(path, u3));
    MemoryUpdate u4; u4.append = "- first again";
    assert(MemoryMaintainer::applyUpdate(path, u4));
    QFile r(path);
    assert(r.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString all = QString::fromUtf8(r.readAll());
    assert(all.contains("- second") && all.contains("- first again"));
    // 整行精确断言：被删的 "- first" 不再作为完整行存在（"first again" 不算）
    assert(!all.split(QLatin1Char('\n')).contains(QStringLiteral("- first")));

    std::printf("MemoryMaintainer self-test OK\n");
    return 0;
}
#endif
