#include "MacroRecorder.h"

#include <QDateTime>
#include <QDir>
#include <QHash>
#include <QJsonDocument>

// ponytail: 录制事件上限。正常任务远达不到；超过后静默丢弃新事件（防长录制
// 撑爆 chat 内存与 LLM digest）。升级路径：溢出时按"保留首尾 + 合并中段"压缩。
static constexpr int kMaxEvents = 800;
// 单条工具参数/结果摘要的截断长度（字符）
static constexpr int kArgCap = 600;
static constexpr int kSummaryCap = 200;

namespace {
QString condensed(QString s, int cap)
{
    s.replace(QLatin1Char('\n'), QLatin1Char(' '));
    if (s.size() > cap) s = s.left(cap) + QStringLiteral("...");
    return s;
}
} // namespace

void MacroRecorder::start(const QString& sessionId)
{
    _active = true;
    _sessionId = sessionId;
    _events = QJsonArray();
    _toolCallCount = 0;
}

void MacroRecorder::cancel()
{
    _active = false;
    _sessionId.clear();
    _events = QJsonArray();
    _toolCallCount = 0;
}

void MacroRecorder::recordUserMessage(const QString& text)
{
    if (!_active || text.trimmed().isEmpty() || _events.size() >= kMaxEvents) return;
    QJsonObject ev;
    ev[QStringLiteral("type")] = QStringLiteral("user");
    ev[QStringLiteral("text")] = condensed(text, 4000);
    _events.append(ev);
}

void MacroRecorder::recordToolRound(const QJsonArray& assistantToolCalls, const QJsonArray& toolResults)
{
    if (!_active || assistantToolCalls.isEmpty()) return;

    // tool_call_id -> {ok, summary}
    QHash<QString, QPair<bool, QString>> resultMap;
    for (const auto& rv : toolResults) {
        auto r = rv.toObject();
        QString id = r[QStringLiteral("tool_call_id")].toString();
        if (id.isEmpty()) continue;
        QString err = r[QStringLiteral("error")].toString();
        QString out = r[QStringLiteral("result")].toString();
        QString summary = err.isEmpty() ? out : err;
        // bash/命令类结果带 exit code 视为失败，与 convertToolResults 的 isError 判定一致
        bool ok = err.isEmpty() && !out.contains(QStringLiteral("exit code"));
        resultMap.insert(id, qMakePair(ok, condensed(summary, kSummaryCap)));
    }

    for (const auto& tcv : assistantToolCalls) {
        if (_events.size() >= kMaxEvents) return;
        auto tc = tcv.toObject();
        QString id = tc[QStringLiteral("id")].toString();
        QString name = tc[QStringLiteral("function")].toObject()[QStringLiteral("name")].toString();
        if (name.isEmpty()) name = tc[QStringLiteral("name")].toString();
        QString argsStr = tc[QStringLiteral("function")].toObject()[QStringLiteral("arguments")].toString();
        if (argsStr.isEmpty()) {
            // Anthropic 格式 input
            QJsonObject input = tc[QStringLiteral("input")].toObject();
            if (!input.isEmpty()) argsStr = QString::fromUtf8(QJsonDocument(input).toJson(QJsonDocument::Compact));
        }
        QJsonObject args;
        if (!argsStr.isEmpty()) {
            QJsonDocument d = QJsonDocument::fromJson(argsStr.toUtf8());
            if (!d.isNull()) args = d.object();
        }

        auto it = resultMap.constFind(id);
        const bool ok = it == resultMap.constEnd() ? false : it.value().first;
        const QString summary = it == resultMap.constEnd() ? QString() : it.value().second;

        QJsonObject ev;
        ev[QStringLiteral("type")] = QStringLiteral("tool");
        ev[QStringLiteral("tool")] = name;
        // 参数整体序列化截断：长参数（apply_patch 的 patchText 等）只留头部
        ev[QStringLiteral("args")] = condensed(QString::fromUtf8(QJsonDocument(args).toJson(QJsonDocument::Compact)), kArgCap);
        ev[QStringLiteral("ok")] = ok;
        if (!summary.isEmpty()) ev[QStringLiteral("summary")] = summary;
        _events.append(ev);
        ++_toolCallCount;
    }
}

QJsonObject MacroRecorder::takeRecording()
{
    if (_events.isEmpty()) {
        cancel();
        return QJsonObject();
    }
    QJsonObject rec;
    rec[QStringLiteral("events")] = _events;
    rec[QStringLiteral("session")] = _sessionId;
    rec[QStringLiteral("at")] = QDateTime::currentDateTime().toString(Qt::ISODate);
    cancel();
    return rec;
}

QString MacroRecorder::firstUserMessage() const
{
    for (const auto& v : _events) {
        auto ev = v.toObject();
        if (ev[QStringLiteral("type")].toString() == QStringLiteral("user"))
            return ev[QStringLiteral("text")].toString();
    }
    return QString();
}

QStringList MacroRecorder::usedTools() const
{
    QStringList tools;
    for (const auto& v : _events) {
        auto ev = v.toObject();
        if (ev[QStringLiteral("type")].toString() != QStringLiteral("tool")) continue;
        QString t = ev[QStringLiteral("tool")].toString();
        if (!t.isEmpty() && !tools.contains(t)) tools.append(t);
    }
    return tools;
}

QString MacroRecorder::buildStepPrompt() const
{
    QStringList lines;
    lines << QStringLiteral("## Recorded workflow");
    lines << QStringLiteral("Follow these steps (recorded from a previous successful run). "
                            "Adapt arguments to the user's current request instead of replaying them verbatim.");
    int step = 0;
    for (const auto& v : _events) {
        auto ev = v.toObject();
        if (ev[QStringLiteral("type")].toString() == QStringLiteral("user")) {
            lines << QStringLiteral("\nUser request was: %1").arg(ev[QStringLiteral("text")].toString());
        } else {
            QString s = ev[QStringLiteral("summary")].toString();
            lines << QStringLiteral("%1. `%2` args: `%3`%4")
                         .arg(++step)
                         .arg(ev[QStringLiteral("tool")].toString(),
                              ev[QStringLiteral("args")].toString(),
                              s.isEmpty() ? QString() : QStringLiteral(" -> ") + s);
        }
    }
    return lines.join(QLatin1Char('\n'));
}

QString MacroRecorder::buildDigest(int maxToolCalls) const
{
    QStringList lines;
    int toolSeen = 0;
    for (const auto& v : _events) {
        auto ev = v.toObject();
        if (ev[QStringLiteral("type")].toString() == QStringLiteral("user")) {
            lines << QStringLiteral("[USER] ") + ev[QStringLiteral("text")].toString();
        } else {
            if (++toolSeen > maxToolCalls) {
                lines << QStringLiteral("[TOOL] ... (remaining %1 tool calls truncated)")
                             .arg(_toolCallCount - maxToolCalls);
                break;
            }
            QString s = ev[QStringLiteral("summary")].toString();
            lines << QStringLiteral("[TOOL] %1(%2)%3")
                         .arg(ev[QStringLiteral("tool")].toString(),
                              ev[QStringLiteral("args")].toString(),
                              s.isEmpty() ? QString() : QStringLiteral(" => ") + s);
        }
    }
    return lines.join(QLatin1Char('\n'));
}
