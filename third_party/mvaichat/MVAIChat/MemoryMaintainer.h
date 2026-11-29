#ifndef MEMORYMAINTAINER_H
#define MEMORYMAINTAINER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QHash>
#include <QPointer>
#include <QJsonObject>
#include "MVAIChat_global.h"

class QNetworkAccessManager;
class QNetworkReply;

/// 一轮自动记忆维护的结果：append 追加新条目（单行 markdown 列表项），
/// remove 删除文件中原样匹配的整行（精确匹配，用于修订/清理过期条目）。
/// 修订 = remove 旧行 + append 新行。
struct MemoryUpdate
{
    QString append;
    QStringList remove;

    bool isEmpty() const
    {
        return append.trimmed().isEmpty() && remove.isEmpty();
    }
};

Q_DECLARE_METATYPE(MemoryUpdate)

/// 长期记忆自动维护器：每轮对话结束后静默调用当前模型，从对话中提取稳定事实，
/// 返回对全局/项目记忆文件的编辑指令（append/remove）。
///
/// 设计原则（与 AIChatTitleGenerator 一致）：
/// 1. 完全独立的非流式请求路径（stream=false），不接入 _streamController，
///    不污染聊天历史，结果只通过 finished/failed 信号回传。
/// 2. 同一时间只允许一个请求；并发请求由调用方负责排队（AIChatDialog 持
///    per-session 队列，多窗口并发不丢请求）。
/// 3. 超时上限 30 秒；失败由调用方静默忽略（游标不推进，下轮重试）。
/// 4. 写入为增量编辑：append 追加、remove 精确整行删除，不做整体覆盖
///    （MEM-2 精神，防并行会话丢条目）。
class MVAICHAT_EXPORT MemoryMaintainer : public QObject
{
    Q_OBJECT
public:
    explicit MemoryMaintainer(QObject* parent = nullptr);
    ~MemoryMaintainer() override;

    /// 设置 API 端点（调用方从发起会话的 per-session 快照读取）。
    /// headers 为模型条目的自定义请求头（{session} 已由调用方替换）
    void setEndpoint(const QString& apiUrl, const QString& apiKey,
                     const QString& model, const QString& apiType,
                     const QJsonObject& headers = QJsonObject());

    bool isBusy() const;
    void cancel();

    /// 发起一次记忆维护请求。digest 含当前记忆内容 + 自上次总结以来的对话。
    /// 旧签名保留并转发到 scopes={"global","project"}（Phase 0 前行为不变）。
    void maintain(const QString& requestId, const QString& digest);

    /// scopes 为本次要维护的记忆域子集：可含 "global" / "project" / "bot"。
    /// 空列表回落到 {"global","project"}。维护提示词只描述被请求的域，模型只需
    /// 返回这些域的键；结果经 finishedScoped 回传。
    void maintain(const QString& requestId, const QString& digest, const QStringList& scopes);

    /// 解析模型返回的 JSON（剥离 markdown 围栏、容忍前后夹带说明文字）。
    /// 兼容两种格式：{"global": "...", "project": "..."}（v1 纯追加）与
    /// {"global": {"append": "...", "remove": ["..."]}, ...}（v2 编辑指令）。
    /// botUpdate / teamUpdate 可为 nullptr（旧调用方只要 global/project[/bot]）。
    /// 成功返回 true 并填充各更新（可为空）。静态纯函数，供自检复用。
    static bool parseSummaryResponse(const QByteArray& data,
                                     MemoryUpdate* globalUpdate,
                                     MemoryUpdate* projectUpdate,
                                     MemoryUpdate* botUpdate = nullptr,
                                     MemoryUpdate* teamUpdate = nullptr);

    /// 把编辑指令应用到记忆文件：先精确删除 remove 列出的整行，再追加 append
    /// （文件不存在则创建；非空文件先补空行分隔）。
    static bool applyUpdate(const QString& path, const MemoryUpdate& update);

    /// Single-entry validation (used by Phase 1 `remember`): non-empty, <=300 chars,
    /// no credential-looking text (refusal regex per docs/personal-agent/02-Phase1
    /// §1.1). Returns false and fills errorOut with a model-readable reason otherwise.
    static bool entryWithinLimits(const QString& entry, QString* errorOut);

    /// Memory-file size validation: plain files (MEMORY.md / memory.md) are capped at
    /// 4000 chars, topic files under topics/ at 16000 chars. A missing file passes.
    /// On overflow returns false and fills errorOut (current size + cap + how to free room).
    static bool fileWithinLimits(const QString& path, QString* errorOut);

    /// Same, but counting the pendingEntry about to be appended (pre-flight check for
    /// `remember`, so an overflow surfaces before the write). Empty pendingEntry is
    /// equivalent to the overload above.
    static bool fileWithinLimits(const QString& path, const QString& pendingEntry,
                                 QString* errorOut);

    /// Number of entries (non-empty, non-heading lines) in the file. Used by the
    /// remember/forget receipts.
    static int countEntries(const QString& path);

    /// 记忆域 → 文件路径的唯一定义（PromptComposer::loadMemory / AIChatRender /
    /// AIChatDialog / FileToolEngine 都按此口径解析，避免多处各写一遍路径）。
    /// scope: "global" → <userDataRoot>/memory.md
    ///        "project" → <projectDir>/.memory.md（projectDir 为空 → 空串）
    ///        "bot"     → <userDataRoot>/bots/<botId>/MEMORY.md（botId 为空 → 空串）
    /// 未知 scope → 空串。userDataRoot 口径同 PromptComposer::loadMemory（按活跃用户隔离）。
    static QString memoryPathForScope(const QString& scope,
                                      const QString& botId,
                                      const QString& projectDir);

Q_SIGNALS:
    void finished(const QString& requestId, const MemoryUpdate& globalUpdate, const MemoryUpdate& projectUpdate);
    /// 本次请求实际覆盖的记忆域 → 更新（只含 maintain() 请求的域）。
    /// key 为 "global" / "project" / "bot"。
    void finishedScoped(const QString& requestId, const QHash<QString, MemoryUpdate>& updates);
    void failed(const QString& requestId, const QString& errorMessage);

private:
    QByteArray buildOpenAIBody(const QString& digest) const;
    QByteArray buildResponsesBody(const QString& digest) const;
    QByteArray buildAnthropicBody(const QString& digest) const;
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
    QStringList m_scopes;   // 当前在途请求覆盖的记忆域（build*Body 据此裁剪提示词）
};

#endif // MEMORYMAINTAINER_H
