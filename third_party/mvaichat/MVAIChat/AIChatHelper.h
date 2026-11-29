#pragma once

#include <QString>
#include <QStringList>
#include <QByteArray>
#include <QSet>
#include <QMap>
#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonValue>
#include <QDateTime>
#include <QVariantMap>
#include <functional>

#include "MVAIChat_global.h"
#include <atomic>
#include "SSEStreamClient.h"
#include "ChatHistory.h"
#include "TokenOptConfig.h"
#include "ToolExecutionTypes.h"
#include "FileToolEngine.h"
#include "TodoListModel.h"

class QNetworkRequest;

namespace AIChatHelper {

    // ── 聊天记录 ZIP 备份（导出/导入）──
    // ponytail: 手写 ZIP(stored, 无压缩)，避免引入 QuaZip 依赖；聊天 JSON 体积小，
    // 压缩收益可忽略。若未来需要压缩/兼容外部 deflate zip，升级为 QuaZip 即可。
    struct ZipEntry {
        QString name;      // 条目名，'/' 分隔的相对路径（UTF-8）
        QByteArray data;
    };
    namespace ZipUtil {
        // 构建 zip 字节流（stored 方式）；空 entries 返回空串。
        // progress(done, total) 在调用线程同步回调（可空）；cancel 置位时中止并返回空。
        QByteArray buildZip(const QVector<ZipEntry>& entries,
            const std::function<void(int, int)>& progress = {},
            const std::atomic_bool* cancel = nullptr);
        // 解析 zip；仅支持 stored(0) 方式，deflate(8) 等其他方式返回错误
        bool parseZip(const QByteArray& zip, QVector<ZipEntry>* outEntries,
            QString* errorOut = nullptr);
        // 校验 zip 条目名是否安全（拒绝绝对路径 / .. / 盘符）
        bool isSafeEntryName(const QString& name);
    }

    // ── Chat timestamp & message helpers ──
    inline QString chatTimestamp() {
        return QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    }
    /// 解析 chatTimestamp() 写出的时间戳（本地时区）。解析不了返回 0。
    /// 回退边界用它把「这条后台任务属于被摘掉的分支吗」判出来（见 AIChatManager::revertCutMsec）。
    inline qint64 chatTimestampMsec(const QString& ts) {
        if (ts.isEmpty()) return 0;
        const QDateTime dt = QDateTime::fromString(ts, QStringLiteral("yyyy-MM-dd HH:mm:ss"));
        return dt.isValid() ? dt.toMSecsSinceEpoch() : 0;
    }
    /// bash background 任务的会话级日志目录：<tmp>/mvaichat-bg/<sessionId>。
    /// 这个约定是**跨模块契约**：BackgroundCommandManager 把日志写成 <dir>/<taskId>.log，
    /// BackgroundTaskWatcher 用 `QFileInfo(logPath).dir().dirName()` 反查任务属于哪个会话，
    /// 所以路径拼装只能有这一处（主代理 ToolExecutionDispatcher 与子代理 SubagentSession 共用）。
    /// sessionId 空 → `_default`（无归属：不会被任何会话认领，只留日志）。
    inline QString bgSessionDir(const QString& sessionId) {
        const QString id = sessionId.trimmed();
        return QDir::tempPath() + QStringLiteral("/mvaichat-bg/")
            + (id.isEmpty() ? QStringLiteral("_default") : id);
    }
    inline QJsonObject chatMessage(const QString& role, const QJsonValue& content) {
        return QJsonObject{{QStringLiteral("role"), role},
                           {QStringLiteral("content"), content},
                           {QStringLiteral("timestamp"), chatTimestamp()}};
    }

    // ── Chat history to Markdown ──
    QString chatHistoryToMarkdown(const QJsonArray& messages, int singleIndex = -1);

    // ── Default URL/Model ──
    QString defaultApiUrl(const QString& apiType);
    QString defaultModelName(const QString& apiType);

    // ── Endpoint URL normalization ──
    // 用户可只填 baseUrl；按 apiType 补全标准路径（/chat/completions、/responses、/messages），
    // URL 已含标准后缀时保持原样。
    QString normalizeEndpointUrl(const QString& rawUrl, const QString& apiType);

    // ── Tool output truncation ──
    // 模型可见的工具结果字符上限。默认 4000（ZCode 的 PERSISTED_OUTPUT_PREVIEW_CHARS 是 2000，
    // 我们取 2 倍：读文件时能一次看到约 80-100 行带行号代码，减少 offset/limit 往返）。
    // 该值可由设置面板调整（tokenOpt.toolResultMaxChars → TokenOptConfig），主代理
    // AIChatDialog 与子代理 SubagentSession 共用同一配置项，不要再各留魔数。
    constexpr int kToolResultMaxCharsDefault = 4000;
    constexpr int kToolResultMaxCharsMin     = 200;
    constexpr int kToolResultMaxCharsMax     = 200000;
    /// 请求侧最后防线（各 Provider::normalizeMessages 里对 role:tool 的硬切）。
    /// 正常工具结果在写入历史时就已按配置裁到上限，正常路径永不触发这里；
    /// 它只兜"未走写入点"的异常长 tool 消息（历史导入、外部注入、旧记录）。
    /// 必须 ≥ 配置上限上限（kToolResultMaxCharsMax）+ 截断提示串，否则用户把回显上限调到
    /// 64000/200000 时会被这层悄悄砍回 20000，看起来像"配置不生效"。
    constexpr int kToolResultRequestGuardChars = kToolResultMaxCharsMax + 4096;
    /// 超长工具结果 → 全文落盘 + 回显 maxLen 字符（切点尽量落在换行边界）
    /// preferTail=true 时回显**尾部**而不是头部：长构建/测试日志的结论与错误都在末尾，
    /// 回显头部等于把最有用的部分丢掉（ZCode bash.ts 的 resultBudget.preview.direction="tail"）。
    QString truncateToolOutput(const QString& content, int maxLen = kToolResultMaxCharsDefault,
                               bool preferTail = false);

    // ── 每工具结果预算（对齐 ZCode 的 ToolEntry.resultBudget）──
    // 统一上限对两类工具明显偏小：
    //   · bash —— 一次构建日志动辄几十 KB，4000 字符只够看开头几条警告，
    //     真正的 error 在末尾（ZCode bash.ts：maxModelBytes 30_000，预览取尾部）；
    //   · grep —— 命中清单是"模型下一步的索引"，250 条被切到 4000 字符后
    //     只剩前几个文件（ZCode 09-grep.md：20KB 模型预算，超出落 artifact）。
    // 这两类用固定下限（floor），设置面板里的 toolResultMaxChars 只能在上调方向生效，
    // 调大仍然是用户说了算，调小不会把预算压回 4000。
    struct ToolResultBudget {
        int maxChars{0};   // 回显上限（字符）
        bool tail{false};  // true=回显尾部
    };
    ToolResultBudget toolResultBudget(const QString& toolName, int configuredChars);

    // ── Tool 结果图片落盘（内存瘦身）──
    // 图片目录：<chatFileDir>/<chatBaseName>/images（删除对话时随会话目录一并清理）
    QString chatImageDirForFile(const QString& chatFilePath);
    // 把 [{data,mimeType}|{url}] 图片写入会话图片目录，返回引用数组
    // 新格式 {file,mimeType}；{url} 原样保留；写盘失败兜底保留内联 data（不丢图）
    QJsonArray spillImagesToDisk(const QJsonArray& images, const QString& chatFilePath);
    // 请求构建时按需读回图片字节：优先内联 data(旧记录)，否则从 file 落盘路径读取
    QByteArray loadImageData(const QJsonObject& imgObj);
    // image_url 块统一物化：内联 dataUrl（存量历史）原样返回；{file,mimeType}（落盘
    // 引用）读回文件并编码为 data:{mime};base64,...；读取失败返回空对象（调用方跳过）
    QJsonObject materializeImageUrl(const QJsonObject& imageUrlObj);

    // ── post_action_state 状态图请求期裁剪（计算机使用循环 token 治理） ──
    // 输入模拟工具每步动作都给工具结果附一张最新全屏截图（kind=post_action_state），
    // 而历史在每轮请求全量重发：不做裁剪则图片数随步数累积，token 平方级膨胀。
    // 新状态图取代旧图（旧的屏幕状态已过时），故只保留最新一条含状态图的消息。
    // 预扫描消息数组，返回含状态图的消息条数
    inline int countStateImageMessages(const QJsonArray& messages)
    {
        int n = 0;
        for (const auto& mv : messages) {
            const QJsonArray imgs = mv.toObject().value(QStringLiteral("_mcp_images")).toArray();
            for (const auto& v : imgs) {
                if (v.toObject().value(QStringLiteral("kind")).toString()
                    == QLatin1String("post_action_state")) { ++n; break; }
            }
        }
        return n;
    }
    // 逐消息调用：本条含状态图且非最新 → 剔除状态图（无 kind 标记的普通图片——
    // screenshot/read_media/用户上传/MCP——不受影响）；stateMsgsRemaining 传
    // countStateImageMessages 的返回值，由本函数递减
    inline QJsonArray filterStateImagesForRequest(const QJsonArray& imgs, int& stateMsgsRemaining)
    {
        if (stateMsgsRemaining <= 0 || imgs.isEmpty()) return imgs;
        bool hasState = false;
        for (const auto& v : imgs) {
            if (v.toObject().value(QStringLiteral("kind")).toString()
                == QLatin1String("post_action_state")) { hasState = true; break; }
        }
        if (!hasState) return imgs;
        const bool isLatest = (stateMsgsRemaining == 1);
        --stateMsgsRemaining;
        if (isLatest) return imgs;  // 最新一条：完整保留，模型据此验证最后一个动作
        QJsonArray kept;
        for (const auto& v : imgs) {
            if (v.toObject().value(QStringLiteral("kind")).toString()
                == QLatin1String("post_action_state")) continue;
            kept.append(v);
        }
        return kept;
    }

    // ── Tool display summary ──
    struct ToolSummaryResult {
        QJsonObject displaySummary;
        QString toolType;
        QString summaryLine;
    };
    ToolSummaryResult buildToolDisplaySummary(const QString& toolName,
        const QString& toolContent, const QString& fileName, const QString& filePath);

    /// read 结果的行号区间。优先取正文行首的 "N: " 前缀（工具输出被回显预算截断后，
    /// 尾部的 "(Showing lines X-Y ...)" 说明会一起被切掉，只剩可见行号可用）；
    /// 取不到时退回扫描尾部说明。返回 false 表示两者都没有（区间按 0 处理）。
    bool readContentLineRange(const QString& toolContent, int* startLine, int* endLine);

    // ── SSE request config ──
    SSEStreamClient::RequestConfig buildRequestConfig(const QString& url,
        const QString& apiKey, const QJsonObject& body,
        int transferTimeout,
        const QJsonObject& customHeaders = QJsonObject());

    // ── HTTP error analysis ──
    struct ErrorResult {
        QString message;
        bool willRetry = false;
        int retryDelay = 0;
        int retryCount = 0;
    };
    MVAICHAT_EXPORT ErrorResult analyzeHttpError(int statusCode, const QString& body,
        const QString& errorString, int retryCount, int maxRetries,
        int networkError = -1);

    // ── Summary error diagnosis ──
    struct SummaryErrorDiagnosis {
        QString reason;
        QStringList details;
    };
    /// transferTimeoutMs: the timeout the caller used for the summary request (0 = unknown).
    /// Needed to tell a local Qt transferTimeout (reported as OperationCanceledError) apart
    /// from a genuine network failure when composing the user-facing reason.
    SummaryErrorDiagnosis diagnoseSummaryError(
        const struct SSEStreamClient::ErrorInfo& streamError,
        const QString& sseErrType, const QString& sseErrMsg,
        const QString& sseStop,
        const QString& url, const QString& key, const QString& model,
        const QString& apiTypeLabel, bool isAnthropic,
        int transferTimeoutMs = 0);

    // ── File encoding detection ──
    struct FileEncodingResult {
        QString content;
        QString encoding;
        bool decoded = false;
    };
    FileEncodingResult detectFileEncoding(const QByteArray& rawData);

    // ── Project structure scanning ──
    struct ProjectStructureResult {
        QStringList srcDirs;
        QStringList buildFiles;
        QStringList configFiles;
        QStringList docFiles;
        QString cmakeContent;
        QString proContent;
        QString pkgContent;
    };
    ProjectStructureResult scanProjectStructure(const QString& projectDir);

    // ── Timing object builder ──
    /// firstTokenMs: TTFT，<0 表示本轮未收到内容 token（则不写入结果）
    /// genMs:        逐 token 生成窗口，<0 表示不可测（则不写 speed）
    /// tokenCount:   本轮 API 返回的输出 token 数，<=0 时按 4 字符≈1 token 估算
    QJsonObject buildTimingObject(qint64 totalMs, qint64 firstTokenMs, qint64 genMs,
                                  int charCount, int tokenCount = -1);

    // ── Async JSON log to file ──
    void logJsonToFileAsync(const QJsonObject& data, const QString& chatDir, bool logEnabled, const QString& suffix);

    // ── 400 调试：截断消息 content，仅保留结构与 role/type 键 ──
    QJsonArray truncateMessagesForDebug(const QJsonArray& messages);

    // ── Build write preview buffer ──
    struct WritePreviewResult {
        QString buffer;
        bool hasPreview = false;
    };
    WritePreviewResult buildWritePreviewBuffer(const QList<ToolCallRequest>& requests);

    // ── Build chat list from chat directory ──
    struct ChatListResult {
        QJsonArray groups;
    };
    /// Item keys per chat: id/filePath/title/updated/messageCount/archived.
    ChatListResult buildChatList(const QString& chatDir,
        const QMap<QString, QString>& customNames);

    /// 全部会话的全文检索（每个会话最多 3 条匹配行）。返回 UI 直接消费的
    /// chats 数组：[{chatFilePath,title,fileName,projectDirName,matches:[...]}]。
    QJsonArray searchChats(const QString& query, int maxResults, const QString& chatDir);

    // ── Archived chats (list filter) ──
    // The flag lives in <chatDir>/archived.json (a set of absolute chat file paths) and
    // deliberately NOT inside the chat file: ChatSession::saveChat rebuilds the whole json
    // from a fixed key set on every round, so an "archived" key stored there would be
    // silently dropped the next time the session saves (the aiTitled bug of the same
    // shape). The index is excluded from the export/import zip, see collectFilesRecursive.
    QSet<QString> readArchivedChats(const QString& chatDir);
    /// Read-modify-write the index; returns false when the file cannot be written.
    bool setChatArchived(const QString& chatDir, const QString& filePath, bool archived);

    // ── 模型命名归一化 ──
    // 统计口径是「模型显示名」= chat config.modelName / 模型配置项的 name。
    // 但子代理（SubagentSession）与压缩请求按 API 模型 ID 归集，历史档案里因此
    // 混入了裸 ID（如 deepseek-v4.1-flash），同一模型被拆成两行。
    // 下面两个工具把裸 ID 折叠回显示名，读取侧统一口径（含历史数据）。
    using ModelNameAliases = QMap<QString, QString>;
    /// 从模型配置列表（[{name, model, ...}]）构造「API 模型 ID → 显示名」表（key 小写）
    ModelNameAliases buildModelNameAliases(const QJsonArray& models);
    /// 裸 ID → 显示名；无映射时返回 trim/折叠空白后的原名（大小写不敏感查表）
    QString canonicalModelName(const ModelNameAliases& aliases, const QString& raw);
    /// 别名表转记账格式，交给 TokenUsageTracker::mergeModelNames 随用量落盘。
    /// 没有它，"模型从配置里删掉"之后归档里的裸 ID 就永远折不回显示名。
    QVariantMap flattenModelAliases(const ModelNameAliases& aliases);

    // ── 用量统计：读会话库（ChatDb::usageRows），按日期 × 模型聚合计量 ──
    //  返回结构：{total, dateRange, attribution, byDateModel[], chats[]}
    //  - total: 全局累计（prompt/completion/cache/request/totalTokens/chatCount）
    //  - dateRange: {min, max}，日期粒度为 yyyy-MM-dd
    //  - attribution: {requestTokens, fallbackTokens, fallbackChats} —— requestTokens
    //    来自逐次请求流水（精确到请求发生那天）；fallbackTokens 来自无流水的旧档案，
    //    按最后活跃日整份挂载（不做均摊）。两者之和 = total.totalTokens
    //  - byDateModel: [{date, models:[{model, prompt/completion/total/request}]}]
    //    唯一聚合事实表：Σ byDateModel ≡ total
    //  - byBot: [{botId, botName, chatCount, <合计>, models:[...]}] —— 同一批 cells 再按
    //    会话所属 bot 折一次，Σ byBot ≡ total 结构性成立（不是第二本账，维度不会漂移）
    //  - chats: 会话明细（按 updated 倒序），含 model/updated/tokens/usageFrom/usageTo/attribution
    QJsonObject buildUsageStatistics(const QString& chatDir);
    /// 同上，额外按 aliases 把归档记录里的裸 API 模型 ID 归一化为显示名。
    /// usageRoot: <AppData> 根的 GUI 线程预取值（空 = 调用方未预取，函数内部自行解析）。
    /// 传预取值是为了让本函数可安全跑在工作线程——Configuration::userDataRoot() 读的
    /// 进程级静态 QString 会被用户切换并发改写，工作线程直接读是数据竞争。
    QJsonObject buildUsageStatistics(const QString& chatDir, const ModelNameAliases& aliases,
                                     const QString& usageRoot = QString());
    /// 同上，外加 bot 显示名表（botId → displayName，GUI 线程预取）。byBot 维度用它把
    /// id 翻成名字；表里没有的 id 回落裸值（bot 已删且档案里没有名字快照）。
    QJsonObject buildUsageStatistics(const QString& chatDir, const ModelNameAliases& aliases,
                                     const QString& usageRoot, const QVariantMap& botNames);
    // 持久化单会话累计用量到 chats.db 的 chat_usage 表（独立于 chat 文件，
    // 清除对话不丢失用量）。一次落盘只 upsert 一行，不再整份重写 usage.json。
    void persistChatUsage(const QString& chatFile, const QJsonObject& chatObj);

    // ── 计算 messages 数组中第一条/最后一条消息的 timestamp ──
    struct MessageTimeRange { QString firstTime; QString lastTime; };
    MessageTimeRange extractMessageTimeRange(const QJsonArray& messages);

    // ── 提取消息的纯文本 ──
    // content 为字符串时原样返回；为块数组（带图/附件消息）时拼接其中的文本块
    // （text / input_text / output_text），忽略图片等非文本块。
    QString messageText(const QJsonObject& message);

    // ── 从首条 user 消息生成对话标题（截断 50 字符），无则用 fallback baseName ──
    QString generateChatTitle(const QJsonArray& messages, const QString& fallbackBaseName);

    // ── Build fallback chat markdown ──
    QString buildChatFallbackMarkdown(ChatHistory* history,
        const QString& streamingContent, const QString& thinkingContent,
        const QString& thinkingMode);

    // ── Open file for preview ──
    struct OpenFileResult {
        enum Action { OpenWithOS, ShowError, ShowContent } action = ShowContent;
        QString absPath;
        QString errorMsg;
        QString content;
        QString lang;
        QString encoding;
    };
    OpenFileResult openFileForPreview(const QString& filePath, FileToolEngine* engine);

    // ── Transcribe audio via Whisper API ──
    // 独立语音识别配置：provider 为空或 "whisper" 且配了 url+key 走 Whisper 兼容端点，
    // 否则回退 Windows 离线识别（SAPI/PowerShell）。
    struct VoiceAsrConfig {
        QString provider;   // "" | "whisper" | "windows"（空=有 whisper 配置则用，否则离线）
        QString apiUrl;     // Whisper 兼容 base URL（自动补 /audio/transcriptions）
        QString apiKey;
        QString model;      // 默认 whisper-1
    };
    void transcribeAudio(const QString& base64Data, const QString& mimeType,
        const VoiceAsrConfig& voice, QObject* context,
        std::function<void(const QString&)> onResult);

    // ── Delete project chat files ──
    /// projectUri 非空表示远程工程：只按 URI 匹配。两台主机上的 /home/dev/app 是
    /// 同一串文本，按目录匹配会把另一台主机的会话一起删掉。
    void deleteProjectChatFiles(const QString& chatDir, const QString& projectDir,
                                const QString& projectUri = QString());

    // ── Delete ALL chat files under chatDir ──
    void clearAllChats(const QString& chatDir);

    // ── 递归收集目录下所有文件为 zip 条目（相对路径，'/' 分隔）──
    QVector<ZipEntry> collectFilesRecursive(const QString& rootDir,
        const std::function<void(int, int)>& progress = {},
        const std::atomic_bool* cancel = nullptr);

    // ── 后台线程导出/导入聊天记录 zip ──
    // progress(done, total) 在调用线程同步回调（可空）；cancel 置位时中止。
    // message 为 UI 可直接显示的结果文案；cancel 中止时 ok=false 且 message 为空。
    struct ChatTransferResult {
        bool ok = false;
        QString message;
    };
    // chatDir → zipPath（含收集/打包/自校验/写盘；成功时 message 含文件数与路径）
    ChatTransferResult exportChatsToZip(const QString& chatDir, const QString& zipPath,
        const std::function<void(int, int)>& progress = {},
        const std::atomic_bool* cancel = nullptr);
    // zipPath → chatDir（含解析/校验/逐文件写入；成功时 message 含导入文件数）
    ChatTransferResult importChatsFromZip(const QString& zipPath, const QString& chatDir,
        const std::function<void(int, int)>& progress = {},
        const std::atomic_bool* cancel = nullptr);

    // ── Append tool results to chat history ──
    void appendToolResultsToHistory(ChatHistory* history, const QJsonArray& results, bool useUserMessage);

    // ── Todo 进度提醒 ──
    /// 构建待办进度 system-reminder（只统计 ownerKey 匹配的待办，主代理传空串）；
    /// 无 pending/in_progress 项时返回空串，调用方跳过注入
    QString buildTodoStateReminder(const QList<TodoItem>& items, const QString& ownerKey = QString());

    /// todowrite 的统一返回文案：数量 + 当前 in_progress 项 + 一步一更新提醒
    QString buildTodoWriteResultText(const QList<TodoItem>& items);

    // ── Parse diff statistics ──
    struct DiffStats {
        int added = 0;
        int removed = 0;
    };
    /// 从工具结果文本里取**真实**增删行：先认结果头部的 `+n/-m` 摘要（FileToolEngine 按
    /// 整文件 diff 生成，与展开的 DIFF 同源），再退到 ```diff``` 块逐行数。取不到返回
    /// false，调用方按工具参数估算即可。主代理的消息摘要与子代理的 displaySummary 共用
    /// 这一份解析 —— 两处各写一遍时，摘要数字会和它下面的工具结果对不上。
    bool parseDiffStatsFromToolResult(const QString& toolContent, DiffStats* out);

    DiffStats parseWriteDiffStatistics(const QString& toolContent, const QJsonObject& toolArgs, const QString& toolName);

    // ── File reference parsing ──
    struct FileRefResult {
        QStringList filePaths;
        QString attachedContent;
        QStringList missingFiles;
        QStringList skippedFiles;
    };
    FileRefResult parseFileReference(const QString& message, const FileToolEngine* engine = nullptr);

    // ── Build assistant JSON message ──
    QJsonObject buildAssistantMessage(const QString& content, const QString& thinking,
        const QString& apiType, const QString& personaName = QString(),
        const QString& personaAvatar = QString());

    // ── Build init/summary request body ──
    QJsonObject buildInitSummaryBody(const QString& apiType, const QString& model,
        const QString& systemPrompt, const QString& userContent);

    /// ZCode `formatCompactSummary`（core/src/compact/prompt.ts）的等价实现：
    /// 剥掉 <analysis> 推理脚手架、把 <summary> 解包成固定的 "Summary:\n" 前缀。
    /// 主代理（AIChatDialog::onSummaryStreamFinished）与子代理（SubagentSession）共用，
    /// 两条压缩链落盘前的格式化只此一份。
    QString formatCompactSummary(const QString& text);

    /// provider 是否在说"这次请求本身太长"（而非鉴权/网络/模型不存在）。
    /// 用于触发 reactive 压缩（ZCode reactiveCompactAfterContextExceeded）：
    /// 主代理与子代理共用同一套文案判定，避免两处 hints 列表漂移。
    bool isPromptTooLongError(const QString& type, const QString& message);

    /// 从超窗报错里解析 token 缺口（"135000 tokens > 128000" → 7000）。
    /// 解析不出返回 -1，调用方退回按比例丢组的兜底。
    int promptTooLongTokenGap(const QString& message);

    // ── Save file with encoding ──
    QString saveFileWithEncoding(const QString& absPath, const QString& content, const QString& encoding);

    // ── Repair tool call path ──
    QJsonObject repairToolCallPath(const QJsonObject& args, const QStringList& detectedPaths);

    // ── Resolve endpoint config (URL/key/model fallback) ──
    struct EndpointConfig {
        QString url;
        QString key;
        QString model;
    };
    EndpointConfig resolveEndpointConfig(const QString& rawUrl, const QString& rawKey,
        const QString& rawModel, const QString& apiType);

    // ── 模型自定义请求头（设置页模型条目的「请求头」）──
    // 用途：网关要求的额外头（OpenCode Go 的 x-opencode-session / user-agent 等）。
    // 值里可写 {session} 占位符，按会话替换成稳定且互不相同的 ID。
    /// 取模型条目的自定义请求头并替换 {session} 占位符。
    /// modelKey 可传显示名（条目 name）或 API 模型 ID，两者都匹配；未配置返回空对象。
    /// sessionToken 为空（联通测试等脱离会话的场景）时占位符临时生成随机 UUID v4。
    QJsonObject modelCustomHeaders(const QJsonArray& models, const QString& modelKey,
        const QString& sessionToken = QString());
    /// 仅替换 {session} 占位符（调用方已直接持有头对象，如设置页联通测试）
    QJsonObject substituteSessionToken(const QJsonObject& headers, const QString& sessionToken);
    /// 套到请求上（在 setAuthHeaders 之后调用：用户配置与默认鉴权头冲突时以用户为准）
    void applyCustomHeaders(QNetworkRequest& req, const QJsonObject& headers);

    // ── Path sanitization ──
    QString sanitizePathForDir(const QString& path);

    /// 工程在 AppData 下占用的子目录名。**本地工程保持 sanitizePathForDir 的历史
    /// 编码不变** —— 改了编码会让用户已有的 chats/ 与快照目录整体失联。
    /// 远程工程用完整 URI 参与编码，并定长截断后附 sha1 后缀：
    /// ① 两台主机上的同名路径 /home/dev/app 不再共用一份元数据；
    /// ② 'ssh://u@h:22/...' 里的 ':' '/' 折叠后仍有哈希兜住碰撞；
    /// ③ 目录名长度有界，不会因深层远程路径撞上 Windows MAX_PATH。
    QString projectFolderName(const QString& projectDir, const QString& projectUri);

    // ── System directory check ──
    /// remote=true 表示这条路径在远端 POSIX 主机上：不能 canonicalFilePath、不能按
    /// Windows 口径判绝对性，也不能大小写折叠（Linux 大小写敏感）。
    bool isSystemDirectory(const QString& filePath, bool remote = false);
    /// 路径是否在程序数据目录（QStandardPaths::AppDataLocation）下：
    /// 记忆/待办等程序自身数据文件位于此，AI 写入视为可信，免外部目录确认
    bool isInAppDataDir(const QString& filePath);
    /// 路径是否在系统 Temp 临时文件目录（QDir::tempPath）下
    bool isInTempDir(const QString& filePath);
    /// AppData 数据目录或 Temp 临时目录，均视为程序自身可信路径，免外部目录确认。
    /// remote=true 恒为 false：那是**本机**的 AppData/Temp，对端同名的 /tmp 不是它。
    bool isInAppDataOrTempDir(const QString& filePath, bool remote = false);

    /// 程序启动时清理历史残留的临时/缓存文件（voice_*、wechat-attachments、
    /// mvaichat-bg 过期会话目录、tool-output、chat-images）。默认只删超过 24h 的
    /// 条目，避免误删仍在运行的后台任务日志。
    void cleanupTempFiles(qint64 maxAgeMs = 24 * 60 * 60 * 1000);

    // ── Byte array to QString decoding ──
    QString bytesToQString(const QByteArray& data);

    // ── Directory tree builder ──
    QJsonArray buildDirTree(const QString& rootPath, int maxDepth);
    /// 远端目录树：输出与 buildDirTree 逐字段同构，前端两套 UI 不用分支。
    /// remote->listDir() 是阻塞调用（内部等 SFTP 回包），**只允许在工作线程上**
    /// 调用本函数；RemoteFileSystem 自带 GUI 线程守卫，违反时会拒绝调用并打日志。
    QJsonArray buildRemoteDirTree(const QSharedPointer<IRemoteFileSystem>& remote,
                                  const QString& rootPath, int maxDepth);

    // ── Token usage JSON builder ──
    // breakdown: per-session 缓存的请求内容分解估算（system/tools/messages），
    // 传入后按 API 真实 prompt_tokens 等比缩放，使三项之和精确等于实际发送 token 数。
    QJsonObject buildTokenUsageJson(const TokenUsage& last, const CumulativeTokenUsage& cumulative, int contextLimit,
                                    const QJsonObject& breakdown = QJsonObject());
    /// 估算单段文本的 token 数（与前端 TokenUsageBar 同启发式：长度/4）
    int estimateTextTokens(const QString& text);
    /// 估算 JSON 值的 token 数
    int estimateValueTokens(const QJsonValue& value);
    /// 按实际发送内容估算上下文分解：system=系统提示词、toolDefs=工具定义、
    /// call{general,task,file,skill}=工具调用/结果（普通/子智能体/文件工具/技能）、
    /// files=图片+读文件内容、chat=对话正文。返回 {system, toolDefs, call{...}, files, chat}（估算值，未缩放）。
    QJsonObject estimateContextBreakdown(const QString& systemPrompt, const QJsonArray& messages, const QJsonArray& tools);

    // ── Windows SAPI speech transcription ──
#ifdef Q_OS_WIN
    QString transcribeWithSAPI(const QString& wavPath);
    QString transcribeWithPowerShell(const QString& wavPath);
#endif

    // ── Play sound file ──
    void playSoundFile(const QString& filename);

    // ── Extract last assistant code from history ──
    QString extractLastAssistantCode(ChatHistory* history);

    // ── Delete a single chat file ──
    void deleteChatFile(const QString& filePath);

    /// 会话被删/被清空前，把它名下的 git checkpoint ref 一并回收。
    /// core 行在这里同步读（一行 JSON，不含 messages），删 ref 的 git 子进程丢后台。
    void releaseCheckpointRefsForChat(const QString& chatPath);

    /// 回收「没有任何会话引用」的 checkpoint ref（每进程每个 chatDir/工作区扫一次，后台线程）。
    /// ref 保活整棵快照树，会话删了不回收等于仓库只增不减。
    void sweepOrphanCheckpointRefs(const QString& chatDir, const QString& workspaceDir);

    // ── Rename a single chat file ──
    struct RenameResult {
        QString oldFilePath;
        QString newFilePath;
        bool success = false;
    };
    RenameResult renameChatFile(const QString& filePath, const QString& newName);

    // ── AI 自动命名（只改 title 字段，不重命名文件） ──
    // chat 文件 config 里的 aiTitled 标记：true 表示标题已被 AI 或用户手动命名过，
    // 第一轮回答完成后的自动命名不再重复触发。
    bool setChatTitle(const QString& filePath, const QString& title);
    bool chatAiTitled(const QString& filePath);
    void markChatAiTitled(const QString& filePath);

    // ── Rename a project folder ──
    // projectUri 非空 = 远程工程，只按 URI 命中（同 deleteProjectChatFiles）。
    void renameProjectFolder(const QString& chatDir,
        const QString& projectDir, const QString& newName,
        const QString& projectUri = QString());

    // ── Build tool definitions for LLM function calling ──
    QJsonArray buildToolDefinitions(const QVector<ToolDef>& additionalDefs);

    // ── Tool category sets ──
    namespace ToolCategory {
        extern const QSet<QString> Edit;
        extern const QSet<QString> Bash;
        extern const QSet<QString> NodeEdit;
        extern const QSet<QString> Write;
        // Desktop-control tools: screen capture / mouse / keyboard / window / UI
        // automation / clipboard / wait. Superset of PermissionEngine's
        // isComputerUseInputTool (that one only lists tools that really move the
        // cursor or change the focused window, so they can share one "computer_use"
        // permission group); this one is the whole user-visible feature set gated by
        // the "computerUseEnabled" switch in the settings page.
        extern const QSet<QString> ComputerUse;
    }

    // Settings-page switch "computerUseEnabled": when off, every ToolCategory::ComputerUse
    // definition is stripped from the tool list handed to the model (main agent and
    // subagents), and the computer-use system prompt layer is skipped. Defaults to ON: a
    // missing key (fresh install, config predating the switch) counts as enabled; only an
    // explicit "false" from the settings switch turns the group off.
    //
    // Cached process-wide: Configuration("textEditor") 每次构造都会同步解析整份 INI，
    // 而这三个开关在每条子代理请求（buildSystemPrompt）和每次工具表过滤上各读一次 ——
    // 4 路子代理并发时是持续的磁盘 IO（stall_stack.log 实测单次 391ms，
    // 栈顶 QSettings::value ← Configuration::getBoolean ← gitContextEnabled）。
    // 写入侧必须在设置保存后调 invalidateSettingsCache()，让下一轮立刻生效。
    bool computerUseEnabled();

    // Settings-page switch "gitContextEnabled": when off, the <gitContext> section
    // (branch / status / recent commits) is skipped from the system prompt (main
    // agent and subagents). Cached like computerUseEnabled(). Defaults to OFF
    // (2026-11-02): a missing key counts as disabled; only an explicit "true" turns
    // the section back on.
    bool gitContextEnabled();

    // Settings-page switch "projectMemoryEnabled": when off, the <memory scope="project">
    // block (the project's .memory.md) is skipped from the system prompt. The main agent
    // reads it once per prompt build; subagents read it here so both paths honour the same
    // switch. Defaults to OFF, same as AIChatDialog::buildSystemPrompt. Cached likewise.
    bool projectMemoryEnabled();

    // 长期记忆的三个开关一次读出（global / project / auto-maintain）。与上面三个共用
    // 同一份缓存：主代理每次拼系统提示词（AIChatDialog::buildSystemPrompt）与每轮收尾
    // （maybeAutoMaintainMemory）各读一遍，各自 new 一次 Configuration 就是每轮两次整份
    // INI 解析 —— stall_stack.log 里那段停在 MemoryMaintainer::toJson 的 476ms 就是
    // 它的尾巴（解析在前、toJson 在后，采样落在后段）。
    struct MemorySwitches {
        bool globalEnabled = false;
        bool projectEnabled = false;
        bool autoMaintain = true;   // 缺省自动维护：只有显式 "false" 才关
    };
    MemorySwitches memorySwitches();

    // 设置页「工具调用」总开关。与上面共用同一份缓存 —— AIChatDialog::startStreaming
    // 每个模型请求读一次（含每个工具轮的后续请求），原实现每轮 new 一次 Configuration。
    bool toolUseEnabled();

    /// 丢弃上面这些开关的进程级缓存。设置页写入 textEditor 配置后调用；
    /// 不调用只会让改动延迟到下次进程启动，不会读到过期以外的错值。
    void invalidateSettingsCache();

    // ── Per-subagent runtime parameters (settings page → 子代理参数) ──
    // Tool-call cap and whole-session timeout of one subagent, keyed by agent name
    // (explore / general / scout / spec-writer / designer / task-planner / goal-evaluator).
    // Stored as two JSON maps in the app config — "agentMaxToolCallsMap" and
    // "agentTimeoutMinMap", agentName → integer — so the settings page stays the single
    // writer. A missing entry means "not configured" and falls back to the defaults below;
    // 0 means "no limit" for both.
    // Defaults: tool calls — general and goal-evaluator uncapped, every other subagent 500;
    //           timeout    — 30 minutes, except general (uncapped, long jobs legitimately
    //                        run past half an hour).
    // Read on demand at subagent construction, so a settings change applies to the next
    // launched subagent without a restart and without changing any exported class layout.
    int subagentMaxToolCalls(const QString& agentName);
    int subagentTimeoutMinutes(const QString& agentName);

}
