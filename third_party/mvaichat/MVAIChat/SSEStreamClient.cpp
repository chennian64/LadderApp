#include "SSEStreamClient.h"
#include "AIStreamProcessor.h"
#include <QNetworkReply>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QElapsedTimer>
#include <QSemaphore>
#include <QThread>
#include <QtDebug>

// ── 为什么解析要单独开线程 ──────────────────────────────────────────────────
// 探针在 GUI 线程上抓到 368ms 的 stall，栈是
//   SSEStreamClient::handleReadyRead → AIStreamProcessor::processLine
//   → OpenAIProvider::parseStreamLine
// 也就是说一次 readyRead 里成百上千行 SSE 的 JSON 解析全压在 GUI 线程上（工具参数
// 增量突发时一包几十 KB 很常见）。切行本身只是 indexOf + 一次 memmove，留着；逐行
// processLine 是纯 CPU 且与界面无关，搬到独立线程后 GUI 只付一次跨线程投递。
//
// 线程约束（唯一真源，改这里之前先读）：
//   * processLine / setThinkingEnabled 只允许 worker 线程调用；
//   * GUI 线程只在 worker 队列排空后才碰 processor（reset/setProvider/takeStreamLog）——
//     abort() 与析构都先 waitParserIdle()，正常收尾本身排在队列最后，因此天然满足；
//   * 事件按"一次读一批"queued 回 GUI；收尾（streamFinished）也排进同一条队列，
//     所以 finished 永远晚于本次读的全部 eventReceived —— 与原同步直连的顺序一致。
namespace {

// 只作为 invokeMethod 的线程亲和 context（无信号槽，不需要 moc）
class SSEParseWorker : public QObject {};

}  // namespace

// 防 429 延时发送：进程级共享状态。g_lastRequestFinish 记录上一次流式请求
// （任意实例、含子代理/内部重发）结束时刻，startRequest 据此错峰。
static int g_requestDelayMs = 0;
static QElapsedTimer g_lastRequestFinish;
// 应用层空闲超时（进程级）。首字看门狗在收到第一个 thinking delta 就解除，
// 之后只剩 Qt 的 transferTimeout（5 分钟）；这一条把「半截思考后静默」的
// 等待窗口压到用户可配的几十秒。
static int g_idleTimeoutMs = SSEStreamClient::kDefaultIdleTimeoutSec * 1000;

void SSEStreamClient::setRequestDelayMs(int ms)
{
    g_requestDelayMs = qMax(0, ms);
}

int SSEStreamClient::requestDelayMs()
{
    return g_requestDelayMs;
}

void SSEStreamClient::setIdleTimeoutMs(int ms)
{
    // 0 = 关闭（退回 Qt transferTimeout 兜底）；上限防止误填超大值把看门狗变成摆设。
    g_idleTimeoutMs = qBound(0, ms, kMaxIdleTimeoutSec * 1000);
}

int SSEStreamClient::idleTimeoutMs()
{
    return g_idleTimeoutMs;
}

qint64 SSEStreamClient::msSinceLastProgress() const
{
    return m_idleClock.isValid() ? m_idleClock.elapsed() : -1;
}

bool SSEStreamClient::isSendDelayed() const
{
    return m_delayTimer && m_delayTimer->isActive();
}

void SSEStreamClient::armIdleWatchdog()
{
    if (g_idleTimeoutMs <= 0 || !m_sending) {
        disarmIdleWatchdog();
        return;
    }
    if (!m_idleTimer) {
        m_idleTimer = new QTimer(this);
        m_idleTimer->setSingleShot(true);
        connect(m_idleTimer, &QTimer::timeout, this, &SSEStreamClient::onIdleTimeout);
    }
    m_idleTimer->start(g_idleTimeoutMs);
}

void SSEStreamClient::disarmIdleWatchdog()
{
    if (m_idleTimer) m_idleTimer->stop();
}

void SSEStreamClient::onIdleTimeout()
{
    if (!m_sending || m_stopping || m_finishing) return;
    disarmIdleWatchdog();
    qWarning() << "[SSE] idle watchdog: no stream event for" << g_idleTimeoutMs
               << "ms, closing the stalled connection";

    // 与 abort() 同款收尾，但错误类型走「对端断流」而不是「用户停止」：
    // AIChatHelper::analyzeHttpError 据此安排一次自动重试，界面也能立刻显示
    // 明确的超时说明，不再干等 5 分钟 transferTimeout。
    ++m_parseGen;   // 让 handleFinished 已排队的收尾 lambda 自动作废，避免重复 streamFinished
    if (m_reply) {
        auto* reply = m_reply;
        m_reply = nullptr;
        reply->disconnect();
        reply->abort();
        reply->deleteLater();
    }
    m_sending = false;
    m_finishing = false;
    waitParserIdle();
    g_lastRequestFinish.start();

    ErrorInfo error;
    error.hasError = true;
    error.statusCode = 200;
    error.networkError = QNetworkReply::RemoteHostClosedError;
    error.errorString = QStringLiteral("Stream idle timeout: no data for %1 s")
                            .arg(g_idleTimeoutMs / 1000);
    Q_EMIT streamFinished(error);
}

SSEStreamClient::SSEStreamClient(QObject* parent)
    : QObject(parent)
{
}

SSEStreamClient::~SSEStreamClient()
{
    abort();
    stopParserThread();
}

void SSEStreamClient::ensureParserThread()
{
    if (m_parseWorker) return;
    m_inflightBatches.store(0, std::memory_order_relaxed);
    m_parseThread = new QThread;
    m_parseThread->setObjectName(QStringLiteral("SSEStreamParse"));
    m_parseWorker = new SSEParseWorker;
    m_parseWorker->moveToThread(m_parseThread);
    m_parseThread->start();
}

void SSEStreamClient::stopParserThread()
{
    if (!m_parseThread) return;
    // 先保证 GUI 侧不再有指针指进来，再让事件循环收尾；quit + wait 之后队列里剩下
    // 的投递随对象析构一并丢弃（此时 gen 早已作废，即使执行也是空转）。
    m_parseThread->quit();
    m_parseThread->wait();
    delete m_parseWorker;
    m_parseWorker = nullptr;
    delete m_parseThread;
    m_parseThread = nullptr;
    // quit() 会丢弃队列里没跑的投递，递减不会发生；线程已经没了，计数归零。
    m_inflightBatches.store(0, std::memory_order_relaxed);
}

void SSEStreamClient::waitParserIdle()
{
    if (!m_parseWorker || !m_parseThread || !m_parseThread->isRunning())
        return;
    // 快路径：没有在途批次 = 解析队列空，worker 不可能还在碰 processor。
    // startRequest 每轮都会调到这里，正常情况（上一轮 finished 之后）计数就是 0，
    // 原先却无条件排一个屏障再 tryAcquire，属于多余的一次跨线程往返。
    if (m_inflightBatches.load(std::memory_order_relaxed) == 0)
        return;
    // 屏障任务排在队尾：队列 FIFO，它执行即代表前面所有批次都跑完了。
    // 栈上的 sem 由本线程 acquire 守着，release 之前不会离开作用域。
    // 5s 兜底：真出现"线程已退出但 isRunning 还没翻"的窗口也只是多等一会儿，
    // 不会把 GUI 线程永久挂在 acquire 上。
    QSemaphore sem(0);
    QMetaObject::invokeMethod(m_parseWorker, [&sem]() { sem.release(); }, Qt::QueuedConnection);
    if (!sem.tryAcquire(1, 5000))
        qWarning() << "[SSE] parse worker drain timeout";
}

void SSEStreamClient::dispatchBatch(const QByteArray& completeLines)
{
    if (completeLines.isEmpty()) return;
    ensureParserThread();
    if (!m_parseWorker) return;

    QObject* gui = this;
    AIStreamProcessor* proc = m_streamProcessor;
    const bool thinking = m_thinkingEnabled;
    const quint64 gen = m_parseGen.load(std::memory_order_relaxed);

    m_inflightBatches.fetch_add(1, std::memory_order_relaxed);
    const bool posted = QMetaObject::invokeMethod(
        m_parseWorker,
        [gui, proc, thinking, gen, completeLines]() {
            auto* self = static_cast<SSEStreamClient*>(gui);
            // 任何 return 路径都要递减，否则 waitParserIdle 的快路径失效。
            struct InflightGuard {
                std::atomic<int>* counter;
                ~InflightGuard() { counter->fetch_sub(1, std::memory_order_relaxed); }
            } inflightGuard{&self->m_inflightBatches};
            // 陈旧批次（已 abort / 已换请求）：连解析都不做
            if (!proc || gen != self->m_parseGen.load(std::memory_order_relaxed))
                return;

            proc->setThinkingEnabled(thinking);
            QVector<StreamEvent> events;
            const int n = completeLines.size();
            int start = 0;
            while (start < n) {
                const int nl = completeLines.indexOf('\n', start);
                if (nl < 0) break;
                int lineEnd = nl;
                if (lineEnd > start && completeLines.at(lineEnd - 1) == '\r') --lineEnd;
                const QByteArray line = completeLines.mid(start, lineEnd - start);
                start = nl + 1;
                if (line.isEmpty()) continue;
                // 中止后本批可能还剩几百行：每行查一次代号，尽早停下（relaxed 读≈1ns）
                if (gen != self->m_parseGen.load(std::memory_order_relaxed))
                    break;
                events.append(proc->processLine(line));
            }
            if (events.isEmpty()) return;

            // 一次读一批事件：GUI 只付一次跨线程投递，而不是每行一次信号
            QMetaObject::invokeMethod(
                gui,
                [gui, gen, events = std::move(events)]() mutable {
                    auto* s = static_cast<SSEStreamClient*>(gui);
                    if (gen != s->m_parseGen.load(std::memory_order_relaxed))
                        return;
                    // 只有「解析出了有效事件」才算数据进展：SSE 的 ': ping' 注释行
                    // 会被解析成 None，只重置 Qt 的 transferTimeout 而不重置本看门狗，
                    // 这样「只发心跳、模型其实卡住」的半死连接也能被收掉。
                    bool hasProgress = false;
                    for (const StreamEvent& ev : events) {
                        if (ev.type != StreamEventType::None) { hasProgress = true; break; }
                    }
                    if (hasProgress) {
                        s->m_idleClock.restart();
                        s->armIdleWatchdog();
                    }
                    for (const StreamEvent& ev : events)
                        emit s->eventReceived(ev);
                    emit s->streamReadyRead();
                },
                Qt::QueuedConnection);
        },
        Qt::QueuedConnection);
    if (!posted)
        m_inflightBatches.fetch_sub(1, std::memory_order_relaxed);
}

void SSEStreamClient::setStreamProcessor(AIStreamProcessor* processor)
{
    m_streamProcessor = processor;
}

void SSEStreamClient::setThinkingEnabled(bool enabled)
{
    m_thinkingEnabled = enabled;
}

void SSEStreamClient::startRequest(QNetworkAccessManager* mgr, const RequestConfig& config)
{
    // 防 429：距上一次请求结束不足 g_requestDelayMs 时推迟到点再发。
    // 此刻 m_sending 仍为 false，等待期间 abort() 停止定时器即可取消本次发送。
    if (g_requestDelayMs > 0 && g_lastRequestFinish.isValid()
        && g_lastRequestFinish.elapsed() < g_requestDelayMs) {
        m_delayedNam = mgr;
        m_delayedCfg = config;
        if (!m_delayTimer) {
            m_delayTimer = new QTimer(this);
            m_delayTimer->setSingleShot(true);
            connect(m_delayTimer, &QTimer::timeout, this, &SSEStreamClient::sendDelayedRequest);
        }
        m_delayTimer->start(g_requestDelayMs - g_lastRequestFinish.elapsed());
        disarmIdleWatchdog();   // 本次请求还没发出，不能让上一轮的空闲定时器误杀
        return;
    }

    m_sending = true;
    m_idleClock.restart();      // 连首字都没有的挂死也算在这条空闲线上
    m_stopping = false;
    m_started = false;
    // 上一轮解析队列里的在途批次作废，并等 worker 排空 —— 调用方在这之后会
    // reset()/setProvider() processor，必须保证 worker 已经不再碰它。
    ++m_parseGen;
    m_finishing = false;
    waitParserIdle();
    // clear() 只清长度保留容量（上一轮大响应的几 MB~几十 MB 会跨轮驻留）；
    // 用 swap 把旧缓冲真正还给分配器，本轮在全新缓冲上增长，压住 idle 地板。
    QByteArray().swap(m_sseBuffer);
    // 注意：不在此重置 m_httpRetryCount —— HTTP 自动重试（scheduleRetry）会再次走
    // startRequest，若清零则重试计数永远为 0，429/5xx/连接错误将无限重试。
    // 计数只在整轮请求成功（handleStreamFinished）或最终失败（handleStreamError）时清零。

    m_retryRequestBody = config.body;
    m_retryUrl = config.url;
    m_retryHeaders = config.headers;

    QNetworkRequest req(config.url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setRawHeader("Accept", "text/event-stream");
    for (const auto& h : config.headers)
        req.setRawHeader(h.first, h.second);
    req.setTransferTimeout(config.transferTimeout);

    if (m_reply) {
        m_reply->disconnect();
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }

    m_reply = mgr->post(req, config.body);
    if (!m_reply) {
        m_sending = false;
        disarmIdleWatchdog();
        ErrorInfo error;
        error.hasError = true;
        error.errorString = QStringLiteral("Failed to create network request");
        Q_EMIT streamFinished(error);
        return;
    }

    connect(m_reply, &QNetworkReply::readyRead, this, &SSEStreamClient::handleReadyRead);
    connect(m_reply, &QNetworkReply::finished, this, &SSEStreamClient::handleFinished);
    armIdleWatchdog();
}

void SSEStreamClient::sendDelayedRequest()
{
    auto* mgr = m_delayedNam;
    auto config = m_delayedCfg;
    m_delayedNam = nullptr;
    if (mgr)
        startRequest(mgr, config);
}

void SSEStreamClient::abort()
{
    if (m_stopping) return;
    disarmIdleWatchdog();
    if (m_delayTimer) m_delayTimer->stop();
    m_delayedNam = nullptr;   // 定时器已触发但槽未执行的竞态窗口：置空即取消本次待发请求
    m_stopping = true;
    // 在途解析批次作废：worker 每行都会查这个代号，正在跑的那一批会在下一行停下
    ++m_parseGen;
    bool wasSending = m_sending || m_finishing;
    if (m_reply) {
        auto* reply = m_reply;
        m_reply = nullptr;
        reply->disconnect();
        reply->abort();
        reply->deleteLater();
    }
    m_sending = false;
    m_finishing = false;
    // 等 worker 真正停下来：返回之后调用方可能立刻 reset()/setProvider() processor
    waitParserIdle();
    m_stopping = false;
    if (wasSending) {
        g_lastRequestFinish.start();
        ErrorInfo error;
        error.hasError = true;
        error.errorString = QStringLiteral("Aborted by user");
        Q_EMIT streamFinished(error);
    }
}

bool SSEStreamClient::isActive() const
{
    return m_sending;
}

bool SSEStreamClient::isStopping() const
{
    return m_stopping;
}

int SSEStreamClient::httpRetryCount() const
{
    return m_httpRetryCount;
}

void SSEStreamClient::setHttpRetryCount(int c)
{
    m_httpRetryCount = c;
}

QByteArray SSEStreamClient::retryRequestBody() const
{
    return m_retryRequestBody;
}

void SSEStreamClient::releaseRetryBuffers()
{
    // swap 与临时空对象：真正把底层堆内存还给分配器（clear 只清长度保留容量）。
    // m_sseBuffer 在 handleFinished 里同样只 clear 不释容——大响应后留几 MB 容量；
    // 走到终态时行数据已消费完（或已中止无用），一并归还。
    QByteArray().swap(m_retryRequestBody);
    QByteArray().swap(m_sseBuffer);
    m_retryUrl = QUrl();
    QList<QPair<QByteArray, QByteArray>>().swap(m_retryHeaders);
}

QUrl SSEStreamClient::retryUrl() const
{
    return m_retryUrl;
}

QList<QPair<QByteArray,QByteArray>> SSEStreamClient::retryHeaders() const
{
    return m_retryHeaders;
}

void SSEStreamClient::handleReadyRead()
{
    if (!m_reply) return;

    if (!m_started) {
        m_started = true;
        Q_EMIT streamReadStarting();
    }

    // HTTP 错误响应体不是 SSE — 原样存入 buffer，不按行解析
    int httpStatus = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (httpStatus >= 400) {
        m_sseBuffer.append(m_reply->readAll());
        return;
    }

    QByteArray chunk = m_reply->readAll();
    if (chunk.isEmpty()) return;

    // 只把"完整行"的前缀切出去：不足一行的尾巴留在这里等下次读补齐。
    // 切行是 indexOf + 一次 memmove，比逐行 JSON 解析便宜两个数量级，留在 GUI 无妨。
    if (!m_sseBuffer.isEmpty()) {
        m_sseBuffer.append(chunk);
        chunk = std::move(m_sseBuffer);
        m_sseBuffer.clear();
    }
    const int nl = chunk.lastIndexOf('\n');
    if (nl < 0) {
        m_sseBuffer = std::move(chunk);   // 整包都不足一行：留着等下一包
        return;
    }
    if (nl + 1 < chunk.size())
        m_sseBuffer = chunk.mid(nl + 1);
    chunk.truncate(nl + 1);
    dispatchBatch(chunk);
}

void SSEStreamClient::handleFinished()
{
    if (!m_reply) return;
    disarmIdleWatchdog();   // 连接已结束，收尾交给解析队列末尾的 streamFinished

    int httpStatus = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    // HTTP 错误时 buffer 里是原始 JSON 错误体（handleReadyRead 跳过了 SSE 解析）
    QByteArray errorBodyFromBuffer;
    if (httpStatus >= 400 && !m_sseBuffer.isEmpty())
        errorBodyFromBuffer = m_sseBuffer;

    ErrorInfo error;
    error.hasError = (m_reply->error() != QNetworkReply::NoError);
    error.statusCode = httpStatus;
    error.networkError = int(m_reply->error());
    error.errorString = m_reply->errorString();
    if (error.hasError) {
        // Qt closes the reply device as soon as it aborts the transfer itself (transferTimeout,
        // TLS failure, connection reset before the body). readAll() on a closed device only
        // prints "QIODevice::read (QNetworkReplyHttpImpl): device not open" and returns nothing,
        // so skip it - whatever body did arrive is already in the buffer.
        if (m_reply->isOpen())
            error.responseBody = m_reply->readAll();
        if (error.responseBody.isEmpty())
            error.responseBody = errorBodyFromBuffer;
    }

    m_reply->deleteLater();
    m_reply = nullptr;

    // 残留按原语义处理：只处理完整行（以 \n 结尾），截断的不完整行丢弃
    // （正常情况下 handleReadyRead 已经把完整行都取走了，这里的 m_sseBuffer 不含 \n）。
    const QByteArray residual = m_sseBuffer;
    m_sseBuffer.clear();

    m_finishing = true;
    QObject* gui = this;
    AIStreamProcessor* proc = m_streamProcessor;
    const bool thinking = m_thinkingEnabled;
    const quint64 gen = m_parseGen.load(std::memory_order_relaxed);
    const bool parseResidual = (httpStatus < 400) && residual.endsWith('\n');

    ensureParserThread();
    // 收尾排进解析队列的末尾：streamFinished 与 eventReceived 走同一条 queued 队列，
    // FIFO 保证本次读的所有事件都先于 finished 落地（等价于原来的同步直连顺序）。
    m_inflightBatches.fetch_add(1, std::memory_order_relaxed);
    const bool posted = QMetaObject::invokeMethod(
        m_parseWorker,
        [gui, gen, proc, thinking, residual, parseResidual, error]() {
            auto* self = static_cast<SSEStreamClient*>(gui);
            struct InflightGuard {
                std::atomic<int>* counter;
                ~InflightGuard() { counter->fetch_sub(1, std::memory_order_relaxed); }
            } inflightGuard{&self->m_inflightBatches};
            QVector<StreamEvent> events;
            if (parseResidual && proc
                && gen == self->m_parseGen.load(std::memory_order_relaxed)) {
                proc->setThinkingEnabled(thinking);
                const QByteArray remaining = residual.trimmed();
                if (!remaining.isEmpty())
                    events.append(proc->processLine(remaining));
            }
            QMetaObject::invokeMethod(
                gui,
                [gui, gen, events = std::move(events), error]() mutable {
                    auto* s = static_cast<SSEStreamClient*>(gui);
                    if (gen != s->m_parseGen.load(std::memory_order_relaxed))
                        return;   // 收尾前已被 abort：那条路径自己发过 streamFinished 了
                    s->m_finishing = false;
                    for (const StreamEvent& ev : events)
                        emit s->eventReceived(ev);
                    s->m_sending = false;
                    g_lastRequestFinish.start();
                    emit s->streamFinished(error);
                },
                Qt::QueuedConnection);
        },
        Qt::QueuedConnection);
    if (!posted)
        m_inflightBatches.fetch_sub(1, std::memory_order_relaxed);
}
