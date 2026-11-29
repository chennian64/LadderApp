#include "AIChatStreamController.h"
#include "SSEStreamClient.h"
#include "AIStreamProcessor.h"
#include "AIProvider.h"
#include "AIChatManager.h"
#include "TokenUsageTracker.h"
#include "MarkdownView.h"
#include "AIChatRender.h"
#include <QTimer>

// 流式推送节流间隔：MV_STREAM_NOTIFY_MS 环境变量可覆盖（10..2000ms，默认 50ms）。
// 2026-09 输入卡顿排查：曾试 200ms 降负（流式观感差，用户否决，恢复 50ms）。
// 50ms 下流式期间 GUI 线程每拍 ~430ms 的 cpu≈0 等待由 [GUI-stall] 栈采样器定位
// （stall_stack.log），待栈证据修复根因后再谈提间隔。
int AIChatStreamController::streamNotifyIntervalMs()
{
    static const int v = [] {
        bool ok = false;
        const int n = qEnvironmentVariableIntValue("MV_STREAM_NOTIFY_MS", &ok);
        if (!ok || n < 10 || n > 2000) return 50;
        return n;
    }();
    return v;
}

AIChatStreamController::AIChatStreamController(AIChatManager* chatManager,
                                               AIStreamProcessor* streamProcessor,
                                               QObject* parent)
    : QObject(parent)
    , _chatManager(chatManager)
    , _streamProcessor(streamProcessor)
{
    m_streamClient = new SSEStreamClient(this);
    m_streamClient->setStreamProcessor(streamProcessor);

    connect(m_streamClient, &SSEStreamClient::streamReadStarting,
            this, &AIChatStreamController::onStreamReadStarting);
    connect(m_streamClient, &SSEStreamClient::eventReceived,
            this, &AIChatStreamController::onEventReceived);
    connect(m_streamClient, &SSEStreamClient::streamReadyRead,
            this, &AIChatStreamController::onStreamReadyRead);
    connect(m_streamClient, &SSEStreamClient::streamFinished,
            this, &AIChatStreamController::onStreamFinished);
}

AIChatStreamController::~AIChatStreamController() {
    if (_streamingThrottle) {
        _streamingThrottle->stop();
        delete _streamingThrottle;
    }
    if (_toolInputThrottle) {
        _toolInputThrottle->stop();
        delete _toolInputThrottle;
    }
}

void AIChatStreamController::startRequest(QNetworkAccessManager* nam,
                                          const SSEStreamClient::RequestConfig& cfg) {
    _aiStopping = false;  // Reset stopping flag — a new request is starting
    // 新逻辑请求：重置首字重试计数并布防看门狗（透明重发共用同一计数，跨请求归零）
    _lastNam = nam;
    _lastCfg = cfg;
    _firstTokenRetryCount = 0;
    m_streamClient->startRequest(nam, cfg);
    if (_firstTokenTimeoutMs > 0)
        armFirstTokenWatchdog();
}

void AIChatStreamController::abort() {
    _aiStopping = true;   // 必须在 m_streamClient->abort() 之前，因为 SSEStreamClient::abort()
                           // 会同步发射 streamFinished → onStreamFinished 需要看到此标志
    disarmFirstTokenWatchdog();
    if (m_streamClient) m_streamClient->abort();
}

bool AIChatStreamController::isActive() const {
    return m_streamClient && m_streamClient->isActive();
}

int AIChatStreamController::httpRetryCount() const { return m_streamClient ? m_streamClient->httpRetryCount() : 0; }
void AIChatStreamController::setHttpRetryCount(int n) { if (m_streamClient) m_streamClient->setHttpRetryCount(n); }

QByteArray AIChatStreamController::retryRequestBody() const { return m_streamClient ? m_streamClient->retryRequestBody() : QByteArray(); }

QUrl AIChatStreamController::retryUrl() const { return m_streamClient ? m_streamClient->retryUrl() : QUrl(); }

QList<QPair<QByteArray,QByteArray>> AIChatStreamController::retryHeaders() const {
    return m_streamClient ? m_streamClient->retryHeaders() : QList<QPair<QByteArray,QByteArray>>();
}

void AIChatStreamController::releaseRequestBuffers() {
    if (m_streamClient) m_streamClient->releaseRetryBuffers();
    // _lastCfg.body 与 SSE retry buffer 是两份独立的"全历史"副本，都要释放：
    // 赋默认构造 RequestConfig 让旧 QByteArray detach 归还堆。
    _lastCfg = SSEStreamClient::RequestConfig();
    _lastNam = nullptr;
}

qint64 AIChatStreamController::retainedRequestBufferBytes() const {
    // QByteArray 按引用计数共享，取 size() 不产生深拷贝
    const qint64 retry = m_streamClient ? m_streamClient->retryRequestBody().size() : 0;
    return retry + qint64(_lastCfg.body.size());
}

// QString::clear() 只清长度不清容量（长思考/长正文后缓冲仍占几 MB~几十 MB）；
// 赋空串会 detach 释放旧数据缓冲，且不改变成员对象地址（AIChatRender 持有的
// const QString* 指针仍指向同一成员，内容为空串，语义与 clear() 一致）。
static inline void releaseString(QString& s) { s = QString(); }

void AIChatStreamController::clearAccumulated() { releaseString(_aiAccumulated); }
void AIChatStreamController::clearContent() { releaseString(_aiContent); }
void AIChatStreamController::clearThinking() { releaseString(_aiThinking); }
void AIChatStreamController::clearAll() {
    releaseString(_aiAccumulated);
    releaseString(_aiThinking);
    releaseString(_aiContent);
    _aiFinishReason.clear();
    _firstTokenMs = -1;
    _lastContentMs = -1;
    _contentReadBursts = 0;
    _readHasContent = false;
    _streamTimer.invalidate();
    _requestUsage = TokenUsage();
    _requestUsageSeen = false;
    _toolCallRetryCount = 0;
    _recentToolCallSigs.clear();
    // Do NOT reset _aiStopping here — it must persist until startRequest()
    // or AIChatDialog::_startStreaming() explicitly resets it. Resetting here
    // would clear the flag before handleStreamFinished() checks isStopping().
}

bool AIChatStreamController::recordToolCall(const QString& name, const QString& args) {
    // 参数两端空白不一致（同一工具同一参数可能带尾随换行）会导致完全相同判定漏报，先规整
    _recentToolCallSigs.append({name.trimmed(), args.trimmed()});
    if (_recentToolCallSigs.size() > kDoomLoopThreshold)
        _recentToolCallSigs.removeFirst();
    return isDoomLoopDetected();
}

bool AIChatStreamController::isDoomLoopDetected(QString* outName) const {
    const int n = _recentToolCallSigs.size();
    if (n < 6) return false;

    // 1) 完全相同调用（name + args 均一致）连续出现 ≥ kIdenticalCallLoopThreshold 次
    const auto& last = _recentToolCallSigs.last();
    int identicalStreak = 1;
    for (int i = n - 2; i >= 0 && identicalStreak < kIdenticalCallLoopThreshold; --i) {
        if (_recentToolCallSigs[i].name == last.name &&
            _recentToolCallSigs[i].args == last.args)
            identicalStreak++;
        else
            break;
    }
    if (identicalStreak >= kIdenticalCallLoopThreshold) {
        if (outName) *outName = last.name;
        return true;
    }

    // 2) 严格交替模式 A,B,A,B,...（≥ kAlternatingLoopThreshold 次调用，即 ≥6 周期）
    if (n >= kAlternatingLoopThreshold) {
        const auto& a = _recentToolCallSigs[n - kAlternatingLoopThreshold];
        const auto& b = _recentToolCallSigs[n - kAlternatingLoopThreshold + 1];
        if (a.name != b.name) {  // 两个不同的调用交替出现才算循环
            bool alternating = true;
            for (int i = n - kAlternatingLoopThreshold + 2; i < n; ++i) {
                const auto& sig = _recentToolCallSigs[i];
                const auto& expect = ((i - (n - kAlternatingLoopThreshold)) % 2 == 0) ? a : b;
                if (sig.name != expect.name || sig.args != expect.args) {
                    alternating = false;
                    break;
                }
            }
            if (alternating) {
                if (outName) *outName = QStringLiteral("%1/%2").arg(a.name, b.name);
                return true;
            }
        }
    }

    // 3) 多件套周期循环（period=3..4）。覆盖 A,B,C,A,B,C 这类"三件套/四件套"轮换。
    //    需窗口尾部出现 ≥3 个完整重复周期（段1==段2==段3），避免误报短重复。
    //    period=1（连续相同）与 period=2（A,B 交替）已分别由上面的规则 1/2 覆盖，
    //    此处只补 period≥3，防止不同阈值互相削弱。
    for (int period = 3; period <= 4; ++period) {
        if (n < period * 3) continue;
        bool cyclic = true;
        for (int k = 1; k <= 2 && cyclic; ++k) {   // 段2==段3、段1==段2
            for (int j = 0; j < period; ++j) {
                const auto& a = _recentToolCallSigs[n - (k + 1) * period + j];
                const auto& b = _recentToolCallSigs[n - k * period + j];
                if (a.name != b.name || a.args != b.args) { cyclic = false; break; }
            }
        }
        if (cyclic) {
            if (outName) *outName = QStringLiteral("period=%1").arg(period);
            return true;
        }
    }

    // 4) 停滞：滑动窗口内同一工具名出现次数过多（即使参数在变）。
    //    覆盖"反复调用同一工具但每次参数不同"的无效循环。
    if (n >= kStagnationWindow) {
        const auto& last = _recentToolCallSigs.last();
        int sameName = 0;
        for (const auto& s : _recentToolCallSigs)
            if (s.name == last.name) ++sameName;
        if (sameName >= kStagnationSameNameLimit) {
            if (outName) *outName = last.name;
            return true;
        }
    }
    return false;
}

void AIChatStreamController::ensureStreamingThrottle() {
    if (_streamingThrottle) return;
    _streamingThrottle = new QTimer(this);
    _streamingThrottle->setSingleShot(true);
    connect(_streamingThrottle, &QTimer::timeout, this, [this](){
        if (_shuttingDownFn && _shuttingDownFn()) return;
        // 多会话并行：后台会话的流节流不推前端（前端只显示活动会话的流内容）
        if (!frontendPushAllowed()) return;
        if (_pushTarget) { _pushTarget(false); return; }   // 辅助对话：改推它自己的桥
        if (_mv) {
            // 用去重版：长度没变（keepalive / 只回 usage 的包）就不发信号，前端也就不必
            // 为一次没有变化的拉取付跨进程往返。合并窗口由 render 侧的 50ms 定时器负责，
            // 所以这里的定时器只用来把同一 tick 的多次 readyRead 合成一次调用。
            if (auto* cr = _mv->chatRender())
                cr->notifyStreamingUpdateThrottled();
        }
    });
}

void AIChatStreamController::stopStreamingThrottle() {
    if (_streamingThrottle) _streamingThrottle->stop();
}

void AIChatStreamController::ensureToolInputThrottle() {
    if (_toolInputThrottle) return;
    _toolInputThrottle = new QTimer(this);
    _toolInputThrottle->setSingleShot(true);
    connect(_toolInputThrottle, &QTimer::timeout, this, [this](){
        if (_shuttingDownFn && _shuttingDownFn()) return;
        // 与流节流同样只推活动会话
        if (!frontendPushAllowed()) return;
        if (_pushTarget) { _pushTarget(true); return; }    // 辅助对话：改推它自己的桥
        if (_mv) {
            if (auto* cr = _mv->chatRender())
                cr->notifyToolInputDelta();
        }
    });
}

void AIChatStreamController::armFirstTokenWatchdog() {
    if (_firstTokenTimeoutMs <= 0) return;
    if (!_firstTokenTimer) {
        _firstTokenTimer = new QTimer(this);
        _firstTokenTimer->setSingleShot(true);
        connect(_firstTokenTimer, &QTimer::timeout, this, &AIChatStreamController::onFirstTokenTimeout);
    }
    _firstTokenTimer->start(_firstTokenTimeoutMs);
}

// 首字看门狗超时：未收到任何内容 token（文本/思考/工具输入）→ 静默中止并重发同一请求。
// 重试上限 kMaxFirstTokenRetries 次，超限后走正常 requestFailed 错误路径收尾。
void AIChatStreamController::onFirstTokenTimeout() {
    if (_shuttingDownFn && _shuttingDownFn()) return;
    if (!isActive() || _aiStopping || _firstTokenResending) return;

    // 已重发 kMaxFirstTokenRetries 次仍无首字：不再重试，合成错误走上层失败路径
    const bool exhausted = _firstTokenRetryCount >= kMaxFirstTokenRetries;
    ++_firstTokenRetryCount;
    qWarning() << "[FirstTokenWatchdog] no content token within" << _firstTokenTimeoutMs << "ms,"
               << "attempt" << _firstTokenRetryCount << "/" << kMaxFirstTokenRetries;

    // 静默中止：SSEStreamClient::abort() 会同步发射 streamFinished，
    // 用 _firstTokenResending 让 onStreamFinished 吞掉这次错误，不走上层失败路径
    _firstTokenResending = true;
    m_streamClient->abort();
    _firstTokenResending = false;

    if (exhausted) {
        SSEStreamClient::ErrorInfo error;
        error.hasError = true;
        error.statusCode = 0;
        error.errorString = QStringLiteral("No first token within %1 min after %2 retries")
                                .arg(_firstTokenTimeoutMs / 60000).arg(kMaxFirstTokenRetries);
        // 打满 HTTP 重试计数：statusCode==0 的错误会被上层按"连接错误"再自动重试
        // 一轮，首字看门狗已重试 5 次即应终局，避免两层重试相乘无限挂起
        setHttpRetryCount(kMaxHttpRetries);
        Q_EMIT requestFailed(error);
        return;
    }

    // 重发同一请求并重新布防看门狗
    clearAccumulated();
    clearContent();
    clearThinking();
    m_streamClient->startRequest(_lastNam, _lastCfg);
    armFirstTokenWatchdog();
}

void AIChatStreamController::onStreamReadStarting() {
    if (_shuttingDownFn && _shuttingDownFn()) return;
    // 正常情况下计时器已由调用方在发出请求时 start()（totalMs 覆盖网络+排队+prefill，
    // TTFT 才有意义）。这里只兜底不走 startStreaming 的直连请求（如压缩摘要流），
    // 那类调用方拿到的是"首字节起算"的时间，会偏小。
    if (!_streamTimer.isValid())
        _streamTimer.start();
    if (_accumNeedsClearOnNextRead) {
        _aiAccumulated.clear();
        _accumNeedsClearOnNextRead = false;
    }
}

void AIChatStreamController::onEventReceived(const StreamEvent& ev) {
    if (_shuttingDownFn && _shuttingDownFn()) return;
    // 首个内容 token（文本/思考/工具输入）到达：解除看门狗并重置超时重试计数。
    // 按事件类型判定而不是 ev.text 非空：Anthropic 的 content_block_start 先以空
    // args 触发一次 ToolInputStart，真增量才带 text。
    switch (ev.type) {
    case StreamEventType::TextStart:
    case StreamEventType::TextDelta:
    case StreamEventType::ReasoningStart:
    case StreamEventType::ReasoningDelta:
    case StreamEventType::ToolInputStart:
    case StreamEventType::ToolInputDelta:
    case StreamEventType::ToolCall:
        disarmFirstTokenWatchdog();
        _firstTokenRetryCount = 0;  // 收到首字：等待时间与超时次数归零（下一轮重新计）
        if (_streamTimer.isValid()) {
            const qint64 nowMs = _streamTimer.elapsed();
            // 真正的 TTFT：与看门狗同一判定（首个内容事件），不能用裸字节到达时间——
            // role 空头块 / message_start / 网关 keepalive 注释都会提前触发一次 readyRead。
            if (_firstTokenMs < 0) _firstTokenMs = nowMs;
            // 逐 token 窗口的右端点：末个带增量的内容事件，而非流结束（末块 usage/
            // [DONE] 与连接关闭可能再挂几百毫秒，混进来会把 tok/s 算低）
            if (!ev.text.isEmpty() || !ev.thinking.isEmpty()) _lastContentMs = nowMs;
            _readHasContent = true;
        }
        break;
    default:
        break;
    }
    if (!ev.thinking.isEmpty()) {
        _aiThinking += ev.thinking;
        Q_EMIT reasoningDelta(ev.thinking);
    }
    switch (ev.type) {
    case StreamEventType::TextStart:
    case StreamEventType::TextDelta:
        _aiContent += ev.text;
        _aiAccumulated += ev.text;
        Q_EMIT textDelta(ev.text);
        break;
    case StreamEventType::ReasoningStart:
    case StreamEventType::ReasoningDelta:
        _aiThinking += ev.text;
        Q_EMIT reasoningDelta(ev.text);
        break;
    case StreamEventType::ToolInputStart:
        if (frontendPushAllowed() && _mv) {
            if (auto* cr = _mv->chatRender()) {
                cr->setRunningTool(ev.name);
                cr->notifyToolStatusUpdate();
            }
        }
        Q_EMIT runningToolChanged(ev.name);
        break;
    case StreamEventType::ToolCall:
        if (frontendPushAllowed() && _mv) {
            if (auto* cr = _mv->chatRender()) {
                cr->setRunningTool(ev.name);
                cr->notifyToolStatusUpdate();
            }
        }
        Q_EMIT runningToolChanged(ev.name);
        break;
    case StreamEventType::ToolInputDelta:
        if (frontendPushAllowed() && _mv) {
            if (auto* cr = _mv->chatRender()) {
                if (!ev.name.isEmpty()) cr->setRunningTool(ev.name);
                // 缓存最新增量（覆盖式），推送经 50ms 节流合并：尾随值不丢，
                // 前端从按 delta 频率拉取降为每 50ms 一次
                cr->setToolInputDelta(ev.id, ev.name, ev.text);
                ensureToolInputThrottle();
                if (!_toolInputThrottle->isActive())
                    _toolInputThrottle->start(streamNotifyIntervalMs());
            }
        }
        Q_EMIT toolInputDeltaReceived(ev.id, ev.name, ev.text);
        break;
    case StreamEventType::RequestFinish:
        if (_provider && !ev.usage.isEmpty()) {
            auto tu = _provider->extractTokenUsage(ev.usage);
            // 按请求（单轮）留一份 usage：本轮 API 没回就是没回，速度分子不能
            // 拿上一轮的 token 数除本阶段的耗时。
            if (!tu.isEmpty()) {
                _requestUsage = tu;
                _requestUsageSeen = true;
                _turnUsage += tu;   // 工具续流/重发的每一轮都并入本轮合计
            }
            if (_usageTracker) {
                // Keep the fallback target in sync with the request that is actually
                // running, so a future accumulate() call that forgets its model
                // argument still lands on the right row instead of "unknown".
                _usageTracker->setActiveModel(_requestModel);
                _usageTracker->setLastUsage(tu);
                _usageTracker->accumulate(_requestModel);
                // 真实读数到账：会话据此判断这笔读数属于压缩前还是压缩后的 payload
                //（压缩判定用，见 ChatSession::usageReadingStale）
                if (_usageReadingHook) _usageReadingHook();
            }
        }
        break;
    case StreamEventType::ProviderError:
        if (!ev.message.isEmpty())
            _aiContent = ev.message;
        if (!ev.finishReason.isEmpty())
            _aiFinishReason = ev.finishReason;
        else
            _aiFinishReason = QStringLiteral("error");
        break;
    default:
        break;
    }
    if (!ev.finishReason.isEmpty() || !ev.metadata["finish_reason"].toString().isEmpty()) {
        QString rawFR = ev.finishReason.isEmpty() ? ev.metadata["finish_reason"].toString() : ev.finishReason;
        _aiFinishReason = rawFR;
    }
}

qint64 AIChatStreamController::generationMs() const {
    // 一次 readyRead 可能裹着几十行 SSE，所以"读了几个包"才是判定依据：
    // 全部内容挤在同一读里（响应被整包缓冲）时，窗口只剩解析几行的耗时，
    // 除出几千 tok/s 的假数——这种情形直接不给速度。
    if (_contentReadBursts < 2 || _lastContentMs < _firstTokenMs) return -1;
    return _lastContentMs - _firstTokenMs;
}

void AIChatStreamController::onStreamReadyRead() {
    if (_shuttingDownFn && _shuttingDownFn()) return;
    // 本回调由 SSEStreamClient 在派发完本次读的所有事件之后发出，正好用来
    // 给"带内容的包"计数（_mv 为空也得记，子代理等无视图场景同理）。
    if (_readHasContent) {
        ++_contentReadBursts;
        _readHasContent = false;
    }
    if (!_mv) return;
    if (auto* cr = _mv->chatRender()) {
        ensureStreamingThrottle();
        // 0ms：只做同 tick 合并，节流/去重交给 notifyStreamingUpdateThrottled 的 50ms 窗口
        if (!_streamingThrottle->isActive())
            _streamingThrottle->start(0);
    }
}

void AIChatStreamController::onStreamFinished(const SSEStreamClient::ErrorInfo& error) {
    if (_shuttingDownFn && _shuttingDownFn()) return;
    // 首字看门狗的静默重发：吞掉 abort 产生的 "Aborted by user"，
    // 不向上层发失败信号（重发由 onFirstTokenTimeout 接管）
    if (_firstTokenResending) return;
    disarmFirstTokenWatchdog();
    if (_aiStopping) {
        Q_EMIT requestFinished();
        return;
    }
    if (error.hasError) {
        Q_EMIT requestFailed(error);
    } else {
        Q_EMIT requestFinished();
    }
}
