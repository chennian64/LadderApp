#ifndef AICHATSTREAMCONTROLLER_H
#define AICHATSTREAMCONTROLLER_H

#include <QObject>
#include <QString>
#include <QByteArray>
#include <QElapsedTimer>
#include <QVector>
#include <QUrl>
#include <functional>
#include <QTimer>
#include "MVAIChat_global.h"
#include "SSEStreamClient.h"
#include "TokenOptConfig.h"

class QTimer;
class QNetworkAccessManager;
class SSEStreamClient;
class AIStreamProcessor;
class AIChatManager;
class AIProvider;
class MarkdownView;
struct StreamEvent;

/// 工具调用签名（用于 doom-loop 检测）
struct ToolCallSig {
    QString name;
    QString args;
};

/// 集中管理 AI 流式响应的状态、SSE 客户端、重试/节流逻辑。
/// 将原 AIChatDialog 中的 _aiAccumulated/_aiContent/_aiThinking/_aiFinishReason/
/// _firstTokenMs/_streamingThrottle/_streamTimer/_accumNeedsClearOnNextRead/
/// _pendingToolCalls/_anthropicBlocks/_recentToolCallSigs/_toolCallRetryCount
/// 等字段和 SSE 事件连接迁入本类。
class MVAICHAT_EXPORT AIChatStreamController : public QObject
{
    Q_OBJECT
public:
    explicit AIChatStreamController(AIChatManager* chatManager,
                                    AIStreamProcessor* streamProcessor,
                                    QObject* parent = nullptr);
    ~AIChatStreamController() override;

    // 依赖注入（在 ctor 之后必须设置）
    void setMarkdownView(MarkdownView* mv) { _mv = mv; }
    void setProvider(AIProvider* p) { _provider = p; }
    void setUsageTracker(class TokenUsageTracker* t) { _usageTracker = t; }
    /// "A real reading landed": called from RequestFinish when the API actually returned
    /// usage. AIChatDialog uses it to stamp the session (ChatSession::noteUsageReading), so
    /// the compaction check can tell a pre-compaction reading from a fresh one — see
    /// ChatSession::usageReadingStale.
    void setUsageReadingHook(std::function<void()> fn) { _usageReadingHook = std::move(fn); }
    void setShuttingDownFn(std::function<bool()> fn) { _shuttingDownFn = std::move(fn); }
    /// 前端推送守卫：仅当本会话是活动会话时允许直推 UI（runningTool/流通知等）。
    /// 多会话并行时后台会话的工具流不得污染活动会话视图。
    void setFrontendPushAllowed(std::function<bool()> fn) { _frontendPushAllowed = std::move(fn); }
    bool frontendPushAllowed() const { return _frontendPushAllowed(); }
    /// 节流推送目标，参数 toolInput = true 表示这次推的是工具入参增量。
    /// 缺省（未设置）推主聊天 render；辅助对话的控制器把它改指 AuxChatBridge，
    /// 否则它的 token 流只会打到主聊天（前端按活动会话重拉，辅助面板一条都收不到）。
    void setPushTarget(std::function<void(bool toolInput)> fn) { _pushTarget = std::move(fn); }

    // 发起请求
    void startRequest(QNetworkAccessManager* nam, const struct SSEStreamClient::RequestConfig& cfg);
    void abort();
    bool isActive() const;
    bool isStopping() const { return _aiStopping; }
    /// 当次请求使用的模型名（用量按模型归集，startRequest 前设置）
    void setRequestModel(const QString& model) { _requestModel = model; }

    // 流状态
    const QString& accumulated() const { return _aiAccumulated; }
    const QString& thinking() const { return _aiThinking; }
    const QString& content() const { return _aiContent; }
    const QString& finishReason() const { return _aiFinishReason; }
    void setAccumulated(const QString& s) { _aiAccumulated = s; }
    void setThinking(const QString& s) { _aiThinking = s; }
    void setContent(const QString& s) { _aiContent = s; }
    void setFinishReason(const QString& r) { _aiFinishReason = r; }
    /// 首个内容 token 相对 _streamTimer 起点（发出请求）的毫秒数，即 TTFT；
    /// <0 表示本轮还没收到任何内容 token（不能当 0 用）
    qint64 firstTokenMs() const { return _firstTokenMs; }
    QElapsedTimer& streamTimer() { return _streamTimer; }
    const QElapsedTimer& streamTimer() const { return _streamTimer; }
    /// 本次请求（单轮 SSE）自己返回的 usage。clearAll 每轮清空，因此不会拿到
    /// 上一轮的残留值；hasRequestUsage() 为假时说明该轮 API 根本没回 usage。
    const TokenUsage& requestUsage() const { return _requestUsage; }
    bool hasRequestUsage() const { return _requestUsageSeen; }
    /// 本轮（一次用户提问 → 最终回复）所有请求的 usage 合计：工具续流的每一轮都在
    /// RequestFinish 处并入。最终回复落盘时写进消息的 timing.usage，供前端展示
    /// 该轮用量明细；新用户轮次开始时由 AIChatDialog::startStreaming 清零。
    const TokenUsage& turnUsage() const { return _turnUsage; }
    void resetTurnUsage() { _turnUsage = TokenUsage(); }
    /// 逐 token 生成窗口（首个内容事件 → 末个内容事件）毫秒，tok/s 的分母。
    /// 用事件而非 totalMs 收尾，才能把末块的 usage/[DONE] 和连接关闭时间排除掉。
    /// 返回 <0 表示不可测（见 .cpp 注释），此时不应给出速度。
    qint64 generationMs() const;

    // 缓冲/重试状态
    int httpRetryCount() const;
    void setHttpRetryCount(int n);
    QByteArray retryRequestBody() const;
    QUrl retryUrl() const;
    QList<QPair<QByteArray,QByteArray>> retryHeaders() const;
    /// 整轮结束（无工具续流）时释放闲置的请求体副本：_lastCfg（首字看门狗重发用，
    /// 轮末已解除布防）+ SSEStreamClient 的 retry body/url/headers 与 SSE 行缓冲。
    /// 两者各≈一份"system+全历史"序列化文本（10MB 级），不释放则常驻到下一请求覆盖，
    /// 即"每会话一整份、随对话线性、重启即消失"的运行期独有驻留。
    /// 失败/重试路径不可调用：scheduleRetry 复用 body、dumpErrorDebug 读取 retry*。
    void releaseRequestBuffers();
    /// 当前闲置驻留的请求体副本字节数（m_retryRequestBody + _lastCfg.body，诊断用）
    qint64 retainedRequestBufferBytes() const;
    /// 内存诊断：流式期间累计文本驻留量（accumulated+thinking+content，不产生拷贝）
    qint64 streamTextChars() const {
        return qint64(_aiAccumulated.size()) + _aiThinking.size() + _aiContent.size();
    }
    /// 内存诊断：SSE 行缓冲容量（透传 SSEStreamClient）
    qint64 sseBufferCapacity() const {
        return m_streamClient ? m_streamClient->sseBufferCapacity() : 0;
    }
    /// 流式/工具输入节流间隔（毫秒）：可用环境变量 MV_STREAM_NOTIFY_MS 覆盖（10..2000），
    /// 用于降频实验——判断"流式期间内存增长"是否随推送频率等比变化（默认 50ms）。
    static int streamNotifyIntervalMs();
    static constexpr int kMaxHttpRetries = 5;

    // 首字等待看门狗：超过超时未收到首个内容 token → 静默重发同一请求
    /// @param timeoutMs 超时毫秒；<=0 关闭看门狗
    void setFirstTokenTimeoutMs(int timeoutMs) { _firstTokenTimeoutMs = timeoutMs; }
    static constexpr int kMaxFirstTokenRetries = 5;

    // 工具调用相关
    QVector<ToolCallSig> recentToolCallSigs() const { return _recentToolCallSigs; }
    void setRecentToolCallSigs(const QVector<ToolCallSig>& v) { _recentToolCallSigs = v; }
    int toolCallRetryCount() const { return _toolCallRetryCount; }
    void setToolCallRetryCount(int n) { _toolCallRetryCount = n; }
    static constexpr int kToolCallRetryLimit = 200;
    static constexpr int kDoomLoopThreshold = 20;   // 工具调用签名滑动窗口大小
    // 循环判定阈值（修改：不限于"完全相同调用"，覆盖同参重复/交替模式）
    static constexpr int kIdenticalCallLoopThreshold = 6;   // 完全相同调用连续出现次数
    static constexpr int kAlternatingLoopThreshold = 12;    // A,B,A,B 交替总调用数（≥6 周期）
    // 扩展判定（覆盖三件套/停滞）：
    static constexpr int kStagnationWindow = 20;       // 停滞判定扫描窗口
    static constexpr int kStagnationSameNameLimit = 10; // 窗口内同一 tool 名出现上限（超限=停滞）

    // 累加清空（在新 AI round 之前）
    void clearAccumulated();
    void clearContent();
    void clearThinking();
    void clearAll();
    void setAccumNeedsClearOnNextRead(bool v) { _accumNeedsClearOnNextRead = v; }
    bool accumNeedsClearOnNextRead() const { return _accumNeedsClearOnNextRead; }

    // doom-loop 检测
    bool recordToolCall(const QString& name, const QString& args);
    bool isDoomLoopDetected(QString* outName = nullptr) const;

    // 流节流
    QTimer* streamingThrottle() const { return _streamingThrottle; }
    void ensureStreamingThrottle();
    void stopStreamingThrottle();
    /// 工具输入增量推送节流（50ms 合并，尾随最新值）：SSE 每个 delta 都直推会让
    /// 前端按 delta 频率做跨进程拉取；setToolInputDelta 保留最新值，节流到期统一推。
    void ensureToolInputThrottle();

    // SSE 客户端访问（用于 SubagentSession 等场景）
    SSEStreamClient* sseClient() const { return m_streamClient; }
    void setThinkingEnabled(bool enabled) { if (m_streamClient) m_streamClient->setThinkingEnabled(enabled); }

Q_SIGNALS:
    void textDelta(const QString& chunk);
    void reasoningDelta(const QString& chunk);
    void toolCallDetected(const QString& name, const QString& args);
    void requestFinished();
    void requestFailed(const SSEStreamClient::ErrorInfo& error);
    void runningToolChanged(const QString& toolName);
    void toolInputDeltaReceived(const QString& id, const QString& name, const QString& text);

private slots:
    void onStreamReadStarting();
    void onEventReceived(const struct StreamEvent& ev);
    void onStreamReadyRead();
    void onStreamFinished(const struct SSEStreamClient::ErrorInfo& error);
    void onFirstTokenTimeout();

private:
    void armFirstTokenWatchdog();
    /// 收到首个内容 token 后解除看门狗
    void disarmFirstTokenWatchdog() { if (_firstTokenTimer) _firstTokenTimer->stop(); }
    AIChatManager* _chatManager{nullptr};
    AIStreamProcessor* _streamProcessor{nullptr};
    SSEStreamClient* m_streamClient{nullptr};
    AIProvider* _provider{nullptr};
    class TokenUsageTracker* _usageTracker{nullptr};
    MarkdownView* _mv{nullptr};
    std::function<bool()> _shuttingDownFn{[]{ return false; }};
    std::function<bool()> _frontendPushAllowed{[]{ return true; }};
    /// 空 = 缺省行为（推主聊天 render），见 setPushTarget
    std::function<void(bool toolInput)> _pushTarget;
    /// Empty = nothing to stamp (tests / no host); see setUsageReadingHook
    std::function<void()> _usageReadingHook;

    // 流状态
    QString _aiAccumulated;
    QString _aiThinking;
    QString _aiContent;
    QString _aiFinishReason;
    QString _requestModel;
    QTimer* _streamingThrottle{nullptr};
    QTimer* _toolInputThrottle{nullptr};
    QElapsedTimer _streamTimer;
    qint64 _firstTokenMs{-1};
    /// 本次请求返回的 usage（每轮随 clearAll 重置，不跨轮残留）
    TokenUsage _requestUsage;
    bool _requestUsageSeen{false};
    /// 本轮（用户提问 → 最终回复）合计 usage：跨工具续流轮累加，只在 startStreaming
    /// 的新用户轮次处清零 —— 不随 clearAll 重置，否则拿到手的只有最后一轮。
    TokenUsage _turnUsage;
    /// 末个内容事件的时刻，与 _firstTokenMs 相减得到逐 token 生成窗口
    qint64 _lastContentMs{-1};
    /// 带内容的网络读次数（一次读可能含几十行 SSE）：<2 说明整包缓冲，窗口测不出速度
    int _contentReadBursts{0};
    bool _readHasContent{false};
    bool _accumNeedsClearOnNextRead{false};
    bool _aiStopping{false};

    // 工具调用
    QVector<ToolCallSig> _recentToolCallSigs;
    int _toolCallRetryCount{0};

    // 首字等待看门狗（长程任务防挂死：超时静默重发同一请求）
    QTimer* _firstTokenTimer{nullptr};
    int _firstTokenTimeoutMs{0};
    int _firstTokenRetryCount{0};
    bool _firstTokenResending{false};   // 静默中止当前请求期间吞掉 streamFinished
    QNetworkAccessManager* _lastNam{nullptr};
    SSEStreamClient::RequestConfig _lastCfg;
};

#endif // AICHATSTREAMCONTROLLER_H
