#ifndef SSESTREAMCLIENT_H
#define SSESTREAMCLIENT_H

#include <QObject>
#include <QByteArray>
#include <QUrl>
#include <QList>
#include <QPair>
#include <QTimer>
#include <QElapsedTimer>
#include <atomic>
#include "MVAIChat_global.h"

class QNetworkReply;
class QNetworkAccessManager;
class QThread;
class AIStreamProcessor;
struct StreamEvent;

class MVAICHAT_EXPORT SSEStreamClient : public QObject
{
    Q_OBJECT
public:
    struct RequestConfig {
        QUrl url;
        QList<QPair<QByteArray,QByteArray>> headers;
        QByteArray body;
        int transferTimeout = 300000;
    };

    struct ErrorInfo {
        bool hasError = false;
        int statusCode = 0;
        /// QNetworkReply::NetworkError (-1 = not captured). errorString is localized,
        /// so any decision that must distinguish "we timed out" from "the peer dropped
        /// the stream" has to look at the enum instead of matching text.
        int networkError = -1;
        QString errorString;
        QByteArray responseBody;
    };

    explicit SSEStreamClient(QObject* parent = nullptr);
    ~SSEStreamClient();

    void setStreamProcessor(AIStreamProcessor* processor);
    void setThinkingEnabled(bool enabled);

    /// AI 完成后到下一次发起请求的最小间隔（毫秒，0 = 不限速，默认 0）：
    /// 上一次流式请求结束（含出错/停止）后，下一次 startRequest 至少间隔该时长，
    /// 防止连续请求触发服务端 429。进程级共享，主会话/子代理/内部重发统一错峰。
    static void setRequestDelayMs(int ms);
    static int requestDelayMs();

    /// 流式空闲看门狗：本轮最后一次「有效 SSE 事件」之后超过该时长仍无新数据，
    /// 就主动中止连接并发出带错误的 streamFinished，让上层走明确的报错/重试链。
    /// 进程级共享（主会话/子代理/内部重发统一生效），写入即生效，0 = 关闭。
    /// 默认 90s：首字看门狗只保护「第一个 token 之前」，thinking 输出一半后
    /// 服务端静默时它已解除，Qt 的 transferTimeout 又要等 5 分钟，期间 UI 一直
    /// 显示「生成中」且无任何提示。设置页可在 0..300 秒之间调整。
    static constexpr int kDefaultIdleTimeoutSec = 90;
    static constexpr int kMaxIdleTimeoutSec = 300;
    static void setIdleTimeoutMs(int ms);
    static int idleTimeoutMs();
    /// 距最后一次有效 SSE 事件的毫秒数；-1 = 本轮尚未发起请求。
    /// 会话僵尸看门狗用它区分「流还活着且在出数据」与「连接吊住」。
    qint64 msSinceLastProgress() const;
    /// 本轮请求是否已收到服务端第一个字节（false = 请求已发出但还在等响应头）。
    /// 前端「正在等待模型响应」与「正在流式输出」两句提示的分界就靠它 —— 只有这一个
    /// 信号能区分「链路已建立、对端还没说话」和「已经在出数据」，不能用空闲时长代替。
    bool hasFirstByte() const { return m_started; }

    /// 429 防抖期间：请求体已构建完、只是还没到点发（m_delayTimer 在跑），此刻
    /// m_sending 仍为 false。send-guard 靠它区分「故意等这一刻」与「根本没发出去」——
    /// 少了这个判断，防抖窗口会被当成空窗卡死直接收尾。
    bool isSendDelayed() const;

    void startRequest(QNetworkAccessManager* mgr, const RequestConfig& config);
    void abort();

    bool isActive() const;
    bool isStopping() const;

    int httpRetryCount() const;
    void setHttpRetryCount(int c);
    static constexpr int maxHttpRetries() { return 5; }

    QByteArray retryRequestBody() const;
    QUrl retryUrl() const;
    QList<QPair<QByteArray,QByteArray>> retryHeaders() const;

    /// 释放重试缓存副本（body≈system+全历史序列化文本）。
    /// m_retryRequestBody 唯一消费者是失败路径的 400 调试落盘（dumpErrorDebug）；
    /// 请求成功/用户停止后无人再读，不清会常驻一整份"当前历史"直到下次 startRequest
    /// 赋值覆盖（会话结束即闲置）。仅主会话流控制器在轮次终态调用。
    void releaseRetryBuffers();

    /// 内存诊断：SSE 行缓冲容量（clear/remove 不缩容量，观察其高水位是否失控）。
    /// 解析挪到 worker 线程后这段缓冲只留"不足一行的尾巴"（完整行读一次就投递走了），
    /// 所以这个值正常情况下常年在几十字节量级 —— 结构体上去了才说明读端出了问题。
    qint64 sseBufferCapacity() const { return qint64(m_sseBuffer.capacity()); }

Q_SIGNALS:
    void streamReadStarting();
    void eventReceived(const StreamEvent& event);
    void streamReadyRead();
    void streamFinished(const SSEStreamClient::ErrorInfo& error);

private:
    void handleReadyRead();
    void handleFinished();
    /// 延时等待到点：取出缓存的 nam/config 真正发出
    void sendDelayedRequest();
    void armIdleWatchdog();
    void disarmIdleWatchdog();
    void onIdleTimeout();

    // ── 解析线程（见 .cpp 顶部注释）────────────────────────────────────────
    void ensureParserThread();
    void stopParserThread();
    /// 屏障：等 worker 把手上的批次跑完（abort/析构用，之后 GUI 才能安全碰 processor）
    void waitParserIdle();
    /// 投递一批**完整行**给 worker 解析
    void dispatchBatch(const QByteArray& completeLines);

    QThread* m_parseThread = nullptr;
    QObject* m_parseWorker = nullptr;
    /// 请求代号：每次真正发起请求/中止都自增一次，worker 侧的陈旧批次据此直接丢弃
    std::atomic<quint64> m_parseGen{0};
    /// 已投递但 worker 还没跑完的批次数（含收尾批次）。waitParserIdle 的快路径：
    /// 为 0 时队列必然是空的，直接返回，不再往 worker 排屏障再阻塞等 5 秒。
    std::atomic<int> m_inflightBatches{0};
    /// 收尾已排进解析队列（等 worker 把最后一批也投回 GUI），abort 时据此避免重复收尾
    bool m_finishing = false;

    QNetworkReply* m_reply = nullptr;
    QByteArray m_sseBuffer;
    bool m_sending = false;
    bool m_stopping = false;
    bool m_thinkingEnabled = true;
    int m_httpRetryCount = 0;
    bool m_started = false;
    QByteArray m_retryRequestBody;
    QUrl m_retryUrl;
    QList<QPair<QByteArray,QByteArray>> m_retryHeaders;
    AIStreamProcessor* m_streamProcessor = nullptr;
    /// 防 429 延时发送：等待期间缓存待发的请求，abort() 停止定时器即取消发送
    QTimer* m_delayTimer = nullptr;
    QNetworkAccessManager* m_delayedNam = nullptr;
    RequestConfig m_delayedCfg;
    /// 空闲看门狗（single-shot，每次有效事件重新布防）
    QTimer* m_idleTimer = nullptr;
    /// 最后一次有效 SSE 事件的时刻；请求发出时先 restart()，把「连首字都没有」
    /// 的挂死也纳入同一条超时线。
    QElapsedTimer m_idleClock;
};

#endif
