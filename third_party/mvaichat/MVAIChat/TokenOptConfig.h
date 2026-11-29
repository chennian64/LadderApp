#ifndef TOKENOPTCONFIG_H
#define TOKENOPTCONFIG_H
#include <QObject>
#include <QString>
#include <QStringList>
#include <QJsonObject>
#include "MVAIChat_global.h"

struct MVAICHAT_EXPORT OverflowStatus {
    bool m_isOverflow{false};
    int m_currentTokens{0};
    int m_windowLimit{0};
    int m_reservedTokens{0};
    QString m_tokenSource;
};

struct MVAICHAT_EXPORT TokenUsage {
    int m_promptTokens{0};
    int m_completionTokens{0};
    int m_cacheHitTokens{0};
    int m_cacheMissTokens{0};
    int m_cacheCreationTokens{0};
    /** 输出中的思考(reasoning) token 数，从 completion_tokens 中扣除可得到纯输出 token 数 */
    int m_reasoningTokens{0};
    QString m_providerType;
    TokenUsage operator+(const TokenUsage& other) const {
        return {m_promptTokens + other.m_promptTokens,
                m_completionTokens + other.m_completionTokens,
                m_cacheHitTokens + other.m_cacheHitTokens,
                m_cacheMissTokens + other.m_cacheMissTokens,
                m_cacheCreationTokens + other.m_cacheCreationTokens,
                m_reasoningTokens + other.m_reasoningTokens,
                m_providerType.isEmpty() ? other.m_providerType : m_providerType};
    }
    TokenUsage& operator+=(const TokenUsage& other) {
        m_promptTokens += other.m_promptTokens;
        m_completionTokens += other.m_completionTokens;
        m_cacheHitTokens += other.m_cacheHitTokens;
        m_cacheMissTokens += other.m_cacheMissTokens;
        m_cacheCreationTokens += other.m_cacheCreationTokens;
        m_reasoningTokens += other.m_reasoningTokens;
        if (m_providerType.isEmpty()) m_providerType = other.m_providerType;
        return *this;
    }
    bool isEmpty() const {
        return m_promptTokens == 0 && m_completionTokens == 0;
    }
    int total() const {
        return m_promptTokens + m_completionTokens;
    }
};

struct MVAICHAT_EXPORT CumulativeTokenUsage {
    int m_totalPromptTokens{0};
    int m_totalCompletionTokens{0};
    int m_totalCacheHitTokens{0};
    int m_totalCacheMissTokens{0};
    int m_totalCacheCreationTokens{0};
    int m_requestCount{0};
    QString m_sessionId;
    void accumulate(const TokenUsage& usage) {
        m_totalPromptTokens += usage.m_promptTokens;
        m_totalCompletionTokens += usage.m_completionTokens;
        m_totalCacheHitTokens += usage.m_cacheHitTokens;
        m_totalCacheMissTokens += usage.m_cacheMissTokens;
        m_totalCacheCreationTokens += usage.m_cacheCreationTokens;
        m_requestCount++;
    }
    void reset() {
        m_totalPromptTokens = 0;
        m_totalCompletionTokens = 0;
        m_totalCacheHitTokens = 0;
        m_totalCacheMissTokens = 0;
        m_totalCacheCreationTokens = 0;
        m_requestCount = 0;
        m_sessionId = QString();
    }
    bool isEmpty() const {
        return m_totalPromptTokens == 0 && m_totalCompletionTokens == 0
            && m_totalCacheHitTokens == 0 && m_totalCacheMissTokens == 0
            && m_totalCacheCreationTokens == 0 && m_requestCount == 0;
    }
};

struct MVAICHAT_EXPORT ProjectInstruction {
    QString m_fileName;
    int m_priority{0};
    QString m_content;
    bool m_truncated{false};
};

class MVAICHAT_EXPORT TokenOptConfig : public QObject {
    Q_OBJECT
public:
    explicit TokenOptConfig(QObject *parent = nullptr);

    void loadFromConfig();
    void validate();

    int pruneMinimum() const { return m_pruneMinimum; }
    int pruneProtect() const { return m_pruneProtect; }
    QStringList pruneProtectedTools() const { return m_pruneProtectedTools; }
    int tailTurns() const { return m_tailTurns; }
    int preserveRecentBudgetMin() const { return m_preserveRecentBudgetMin; }
    int preserveRecentBudgetMax() const { return m_preserveRecentBudgetMax; }
    double preserveRecentBudgetRatio() const { return m_preserveRecentBudgetRatio; }
    bool compactionAuto() const { return m_compactionAuto; }
    int compactionReserved() const { return m_compactionReserved; }
    /** 压缩触发阈值：上下文使用量达到 compactionPercent%（0~100，默认 100）时触发；
     *  实际上限由 TokenOptimizer 按 ZCode 预算表（window − 21K 输出预留 − 13K 缓冲）收紧 */
    double compactionPercent() const { return m_compactionPercent; }
    void setCompactionPercent(double v) { m_compactionPercent = v; }
    /** 微压缩（ZCode compact/microcompact.ts）：**默认关闭**，与 ZCode 一致（opt-in）。
     *  开启后每次请求前把最老几组工具结果替换成占位符并写回 provider-visible 历史，
     *  省 token 但可能丢细节（模型需重读文件），按工作负载自行决定。 */
    bool microcompactEnabled() const { return m_microcompactEnabled; }
    void setMicrocompactEnabled(bool v) { m_microcompactEnabled = v; }
    int maxLines() const { return m_maxLines; }
    int maxBytes() const { return m_maxBytes; }
    bool passthrough() const { return m_passthrough; }
    /** 首字等待超时（分钟，默认 5）：流式请求超过该时长未收到首个内容 token
     *  时后台自动重发同一请求（最多 kMaxFirstTokenRetries 次），保证长程任务不断开 */
    int firstTokenTimeoutMin() const { return m_firstTokenTimeoutMin; }
    void setFirstTokenTimeoutMin(int v) { m_firstTokenTimeoutMin = v; }
    /** AI 完成后延时发送（毫秒，默认 0 不限速）：上一次流式请求结束后，下一次
     *  发往模型服务器的请求至少间隔该时长，防止连续请求触发 429（SSEStreamClient 使用） */
    int requestDelayMs() const { return m_requestDelayMs; }
    void setRequestDelayMs(int v) { m_requestDelayMs = v; }
    int contextLimit() const { return m_contextLimit; }
    void setContextLimit(int v) { m_contextLimit = v; }
    int outputLimit() const { return m_outputLimit; }
    void setOutputLimit(int v) { m_outputLimit = v; }
    /** 单条工具结果进入历史时保留的字符数（默认 2000，对齐 ZCode 落盘预览）。
     *  超出部分全文落在 tool-output 目录，模型按提示里的路径用 Grep / offset+limit 读回。
     *  取值 200~200000；调大 = 少裁剪多上下文，调小 = 更省 token 但更多回读轮次。 */
    int toolResultMaxChars() const { return m_toolResultMaxChars; }
    void setToolResultMaxChars(int v) { m_toolResultMaxChars = v; }

    QJsonObject toJson() const;
    void fromJson(const QJsonObject& obj);

private:
    int m_pruneMinimum{20000};
    int m_pruneProtect{40000};
    QStringList m_pruneProtectedTools{"skill"};
    int m_tailTurns{2};
    int m_preserveRecentBudgetMin{2000};
    int m_preserveRecentBudgetMax{8000};
    double m_preserveRecentBudgetRatio{0.25};
    bool m_compactionAuto{true};
    int m_compactionReserved{0};
    double m_compactionPercent{80.0};
    bool m_microcompactEnabled{false};
    int m_maxLines{2000};
    int m_maxBytes{51200};
    bool m_passthrough{false};
    int m_firstTokenTimeoutMin{5};
    int m_requestDelayMs{0};
    int m_contextLimit{1000000};
    int m_outputLimit{384000};
    int m_toolResultMaxChars{4000};
};

#endif
