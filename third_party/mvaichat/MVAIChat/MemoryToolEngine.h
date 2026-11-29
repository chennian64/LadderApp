#ifndef MEMORYTOOLENGINE_H
#define MEMORYTOOLENGINE_H

#include <QString>
#include <QStringList>
#include <QList>
#include <QPair>
#include <QJsonObject>
#include "MVAIChat_global.h"

/// `recall` 工具的解析出的记忆文件路径（调用方用
/// `MemoryMaintainer::memoryPathForScope` 解析好；空串 = 该域不可用，检索时跳过）。
struct MVAICHAT_EXPORT MemoryScopePaths
{
    QString global;
    QString project;
    QString bot;
    /// team 域（Personal Agent · Phase 2）：全员 bot 共享的长期记忆，所有 bot 可读，
    /// 只有主 bot 可写（写权限在 ToolExecutionDispatcher::executeMemoryTool 内校验）。
    QString team;
};

/// Execution engine for the long-term memory tools (Personal Agent · Phase 1):
/// `remember` / `forget` / `recall`.
///
/// recall: keyword search over the memory files — the query is tokenized (ASCII words
/// split on non-alphanumerics, CJK by character bigrams) and matched against every
/// line; hits are ranked by token count and returned with their scope and file path.
/// An empty query lists every entry of the selected scope(s).
/// remember / forget: append one entry to / remove one entry from a memory file
/// (through MemoryMaintainer's validation and incremental edit), with a
/// journal.jsonl audit trail.
///
/// No QObject / no global state: the caller (ToolExecutionDispatcher's SyncMainThread
/// branch) runs it on the main thread — memory files have a 50KB read cap and line
/// matching costs nothing.
class MVAICHAT_EXPORT MemoryToolEngine
{
public:
    /// Tool entry point. Dispatches on toolName to recall / remember / forget.
    /// Returns true with resultOut filled (possibly an explanatory text), or false
    /// with errorOut filled.
    static bool execute(const QString& toolName, const QJsonObject& args,
                        const MemoryScopePaths& paths,
                        QString& resultOut, QString& errorOut);

    /// remember. args: { "scope"(required) global|project|bot, "entry"(required) the
    /// one-line fact, "topic" optional (bot scope only — writes to
    /// <botDir>/topics/<topic>.md), "replace" optional (existing entry text to replace,
    /// exact match preferred, unique-substring fallback) }. The source suffix is
    /// always appended by the engine.
    static bool remember(const QJsonObject& args, const MemoryScopePaths& paths,
                         QString& resultOut, QString& errorOut);

    /// forget. args: { "scope"(required), "entry"(required) the entry text to remove
    /// (exact match preferred, unique-substring fallback), "topic" optional (restrict
    /// the search to that topic file) }.
    /// A miss or an ambiguous match (several lines) returns false with disambiguation
    /// guidance.
    static bool forget(const QJsonObject& args, const MemoryScopePaths& paths,
                       QString& resultOut, QString& errorOut);

    /// Search the given "scope -> path" list. Empty paths / missing / unreadable files
    /// are skipped. An empty query lists all entries (scope headers kept).
    /// maxHits <= 0 means no truncation.
    /// Returns a string usable directly as the tool result (never empty).
    static QString recall(const QList<QPair<QString, QString>>& files,
                          const QString& query, int maxHits = 20);

    /// 中英混合分词：ASCII 字母数字按非字母数字切分（长度 < 2 的词丢弃），
    /// CJK 等宽字符按二元切分（单字串保留整词）。全部小写、去重。
    /// 静态纯函数，便于单测。
    static QStringList tokenize(const QString& query);
};

#endif // MEMORYTOOLENGINE_H
